/* Do not force UNIX2003 feature macros: Tiger needs the original BSD ABI. */
#include "strappy_chatgpt_signin.h"
#include "strappy_core.h"
#include "XPFoundation/strappy_ipc_platform.h"
#include <curl/curl.h>
#include <openssl/bn.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/rsa.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#define SIGNIN_LIMIT (2U * 1024U * 1024U)
#define TOKEN_LIMIT (64U * 1024U)
#define ISSUER "https://auth.openai.com"
#define RESOURCE "https://api.openai.com/v1"
#define DIRECT_SCOPE "chatgpt.tokens.use.direct"
#define SCOPES "openid profile email offline_access resource.invoke " DIRECT_SCOPE

static char *signin_cainfo;
struct strappy_chatgpt_attempt {
  strappy_chatgpt_configuration config;
  int listener;
  char *url, *client_id, *subject, *code;
  char redirect[128], state[65], nonce[65], verifier[65];
  long long deadline;
  int used;
};
struct signin_buffer { char *data; size_t length; };
struct signin_transfer { strappy_chatgpt_cancel cancel; void *context; };

void strappy_chatgpt_default_configuration(strappy_chatgpt_configuration *c)
{
  c->authorize_url = ISSUER "/api/accounts/authorize";
  c->token_url = ISSUER "/api/accounts/oauth/token";
  c->jwks_url = ISSUER "/.well-known/jwks.json";
  c->revoke_url = ISSUER "/api/accounts/oauth/revoke";
  c->models_url = RESOURCE "/models";
}
int strappy_chatgpt_set_cainfo(const char *path, char **error)
{
  char *copy = strappy_string_duplicate(path);
  if (!copy || !*copy) {
    free(copy); strappy_set_error(error,"ChatGPT CA certificate path is missing."); return 0;
  }
  if (curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK) {
    free(copy); strappy_set_error(error,"Could not initialize ChatGPT HTTPS."); return 0;
  }
  free(signin_cainfo); signin_cainfo = copy; return 1;
}
static void wipe_json(cJSON *v)
{
  for (; v; v=v->next) {
    if (v->valuestring) OPENSSL_cleanse(v->valuestring,strlen(v->valuestring));
    wipe_json(v->child);
  }
}
void strappy_chatgpt_json_destroy(cJSON *v)
{
  wipe_json(v); cJSON_Delete(v);
}
static const char *text(const cJSON *v, const char *key)
{
  const cJSON *item = cJSON_GetObjectItemCaseSensitive(v,key);
  return cJSON_IsString(item) && item->valuestring ? item->valuestring : "";
}
static int unique_object(const cJSON *v)
{
  const cJSON *a, *b;
  if (!cJSON_IsObject(v)) return 0;
  for (a=v->child; a; a=a->next) {
    if (!a->string) return 0;
    for (b=a->next; b; b=b->next)
      if (b->string && !strcmp(a->string,b->string)) return 0;
  }
  return 1;
}
static int bounded(const char *v, size_t maximum)
{
  const unsigned char *p = (const unsigned char *)v;
  if (!p || !*p || strlen(v)>maximum) return 0;
  for (; *p; ++p) if (*p<32U || *p==127U) return 0;
  return 1;
}
void strappy_chatgpt_credentials_init(strappy_chatgpt_credentials *c)
{ memset(c,0,sizeof(*c)); }
void strappy_chatgpt_credentials_destroy(strappy_chatgpt_credentials *c)
{
  strappy_secure_free_string(c->client_id); strappy_secure_free_string(c->subject);
  strappy_secure_free_string(c->email); strappy_secure_free_string(c->id_token);
  strappy_secure_free_string(c->access_token); strappy_secure_free_string(c->refresh_token);
  strappy_secure_free_string(c->scope); memset(c,0,sizeof(*c));
}
cJSON *strappy_chatgpt_credentials_json(const strappy_chatgpt_credentials *c)
{
  cJSON *v = cJSON_CreateObject();
  char expiry[32], earliest[32];
  snprintf(expiry,sizeof(expiry),"%lld",c->expires_at_ms);
  snprintf(earliest,sizeof(earliest),"%lld",c->earliest_refresh_at_ms);
  if (!v || !cJSON_AddStringToObject(v,"client_id",c->client_id ? c->client_id : "") ||
      !cJSON_AddStringToObject(v,"subject",c->subject ? c->subject : "") ||
      !cJSON_AddStringToObject(v,"email",c->email ? c->email : "") ||
      !cJSON_AddStringToObject(v,"id_token",c->id_token ? c->id_token : "") ||
      !cJSON_AddStringToObject(v,"access_token",c->access_token ? c->access_token : "") ||
      !cJSON_AddStringToObject(v,"refresh_token",c->refresh_token ? c->refresh_token : "") ||
      !cJSON_AddStringToObject(v,"scope",c->scope ? c->scope : "") ||
      !cJSON_AddStringToObject(v,"expires_at_ms",expiry) ||
      !cJSON_AddStringToObject(v,"earliest_refresh_at_ms",earliest)) {
    strappy_chatgpt_json_destroy(v); return NULL;
  }
  return v;
}
int strappy_chatgpt_credentials_read(const cJSON *v, strappy_chatgpt_credentials *c)
{
  char *end = NULL;
  strappy_chatgpt_credentials_init(c);
  if (!unique_object(v)) return 0;
  c->client_id=strappy_string_duplicate(text(v,"client_id"));
  c->subject=strappy_string_duplicate(text(v,"subject"));
  c->email=strappy_string_duplicate(text(v,"email"));
  c->id_token=strappy_string_duplicate(text(v,"id_token"));
  c->access_token=strappy_string_duplicate(text(v,"access_token"));
  c->refresh_token=strappy_string_duplicate(text(v,"refresh_token"));
  c->scope=strappy_string_duplicate(text(v,"scope"));
  errno=0; c->expires_at_ms=strtoll(text(v,"expires_at_ms"),&end,10);
  if (!c->client_id || !c->subject || !c->email || !c->id_token ||
      !c->access_token || !c->refresh_token || !c->scope || errno || !end || *end ||
      c->expires_at_ms<0 || strlen(c->client_id)>512 || strlen(c->subject)>512 ||
      strlen(c->id_token)>TOKEN_LIMIT || strlen(c->access_token)>TOKEN_LIMIT ||
      strlen(c->refresh_token)>TOKEN_LIMIT || strlen(c->scope)>4096) {
    strappy_chatgpt_credentials_destroy(c); return 0;
  }
  errno=0;
  c->earliest_refresh_at_ms=strtoll(text(v,"earliest_refresh_at_ms"),&end,10);
  if (errno || !end || *end || c->earliest_refresh_at_ms<0) {
    strappy_chatgpt_credentials_destroy(c); return 0;
  }
  return 1;
}
int strappy_chatgpt_has_direct_scope(const char *scope)
{
  const char *p=scope;
  if (!p) return 0;
  while (*p) {
    size_t n;
    while (*p==' ') ++p;
    n=strcspn(p," ");
    if (n==strlen(DIRECT_SCOPE) && !strncmp(p,DIRECT_SCOPE,n)) return 1;
    p+=n;
  }
  return 0;
}
static int random_hex(char out[65])
{
  unsigned char bytes[32];
  size_t i;
  static const char hex[]="0123456789abcdef";
  if (RAND_bytes(bytes,(int)sizeof(bytes))!=1) return 0;
  for (i=0; i<sizeof(bytes); ++i) {
    out[i*2]=hex[bytes[i]>>4]; out[i*2+1]=hex[bytes[i]&15];
  }
  out[64]=0; OPENSSL_cleanse(bytes,sizeof(bytes)); return 1;
}
char *strappy_chatgpt_new_host_id(void)
{
  char hex[65], uri[64];
  if (!random_hex(hex)) return NULL;
  hex[12]='4'; hex[16]="89ab"[(unsigned char)hex[16]&3U];
  snprintf(uri,sizeof(uri),"urn:uuid:%.8s-%.4s-%.4s-%.4s-%.12s",
    hex,hex+8,hex+12,hex+16,hex+20);
  return strappy_string_duplicate(uri);
}
static char *base64url(const unsigned char *bytes, size_t n)
{
  char *out; size_t i;
  if (n>TOKEN_LIMIT) return NULL;
  out=malloc(4*((n+2)/3)+1);
  if (!out) return NULL;
  if (EVP_EncodeBlock((unsigned char *)out,bytes,(int)n)<0) { free(out); return NULL; }
  for (i=0; out[i]; ++i) {
    if (out[i]=='+') out[i]='-';
    if (out[i]=='/') out[i]='_';
    if (out[i]=='=') { out[i]=0; break; }
  }
  return out;
}
static unsigned char *decode64(const char *input, size_t n, size_t *length)
{
  char *tmp; unsigned char *out; size_t i, pad; int decoded;
  *length=0;
  if (!n || n>TOKEN_LIMIT || n%4==1) return NULL;
  tmp=malloc(n+5); out=malloc(n+4);
  if (!tmp || !out) { free(tmp); free(out); return NULL; }
  for (i=0; i<n; ++i) {
    char c=input[i];
    if (!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_')) {
      free(tmp); free(out); return NULL;
    }
    tmp[i]=c=='-' ? '+' : (c=='_' ? '/' : c);
  }
  pad=(4-n%4)%4; for (i=0; i<pad; ++i) tmp[n+i]='=';
  tmp[n+pad]=0; decoded=EVP_DecodeBlock(out,(const unsigned char *)tmp,(int)(n+pad));
  OPENSSL_cleanse(tmp,n+pad); free(tmp);
  if (decoded<0 || (size_t)decoded<pad) { free(out); return NULL; }
  *length=(size_t)decoded-pad; out[*length]=0; return out;
}
static size_t receive_body(char *bytes, size_t size, size_t count, void *context)
{
  struct signin_buffer *b=context;
  char *next; size_t n;
  if (size && count>SIGNIN_LIMIT/size) return 0;
  n=size*count;
  if (b->length>SIGNIN_LIMIT-n) return 0;
  next=realloc(b->data,b->length+n+1);
  if (!next) return 0;
  b->data=next; memcpy(next+b->length,bytes,n); b->length+=n; next[b->length]=0;
  return n;
}
static int progress(void *context, curl_off_t a, curl_off_t b,
  curl_off_t c, curl_off_t d)
{
  struct signin_transfer *t=context;
  (void)a; (void)b; (void)c; (void)d;
  return t->cancel && t->cancel(t->context);
}
static int permitted_url(const char *url)
{
  if (!url) return 0;
  if (!strncmp(url,"https://",8)) return 1;
#ifdef STRAPPY_ENABLE_LOOPBACK_HTTP_TESTS
  if (!strncmp(url,"http://127.0.0.1:",17)) return 1;
#endif
  return 0;
}
/* No redirect following, cookies, raw server diagnostics or TLS downgrade.
 * Even OAuth error bodies may contain sensitive data, so expose fixed errors. */
static int http_request(const char *url, const char *form, const char *token,
  char **body, long *status, strappy_chatgpt_cancel cancel, void *context,
  char **error)
{
  CURL *curl; CURLcode result; struct curl_slist *headers=NULL;
  struct signin_buffer b={NULL,0}; struct signin_transfer t={cancel,context};
  char *authorization=NULL; int ok=0;
  *body=NULL; *status=0;
  if (!permitted_url(url) || (token && !bounded(token,TOKEN_LIMIT))) goto done;
  curl=curl_easy_init();
  if (!curl) goto done;
  headers=curl_slist_append(headers,"Accept: application/json");
  if (!headers) { curl_easy_cleanup(curl); goto done; }
  if (token) {
    struct curl_slist *next;
    authorization=malloc(strlen(token)+23);
    if (authorization) snprintf(authorization,strlen(token)+23,"Authorization: Bearer %s",token);
    next=authorization ? curl_slist_append(headers,authorization) : NULL;
    if (!next) { curl_easy_cleanup(curl); goto done; }
    headers=next;
  }
#define OPT(k,v) do { if (curl_easy_setopt(curl,k,v)!=CURLE_OK) goto cleanup; } while (0)
  OPT(CURLOPT_URL,url); OPT(CURLOPT_HTTPHEADER,headers);
  OPT(CURLOPT_NOSIGNAL,1L); OPT(CURLOPT_FOLLOWLOCATION,0L);
  OPT(CURLOPT_SSL_VERIFYPEER,1L); OPT(CURLOPT_SSL_VERIFYHOST,2L);
  OPT(CURLOPT_CONNECTTIMEOUT,15L); OPT(CURLOPT_TIMEOUT,45L);
  OPT(CURLOPT_WRITEFUNCTION,receive_body); OPT(CURLOPT_WRITEDATA,&b);
  OPT(CURLOPT_NOPROGRESS,0L); OPT(CURLOPT_XFERINFOFUNCTION,progress);
  OPT(CURLOPT_XFERINFODATA,&t);
  if (signin_cainfo) OPT(CURLOPT_CAINFO,signin_cainfo);
  if (form) { OPT(CURLOPT_POSTFIELDS,form); OPT(CURLOPT_POSTFIELDSIZE,(long)strlen(form)); }
  if (cancel && cancel(context)) goto cleanup;
  result=curl_easy_perform(curl);
  ok=result==CURLE_OK && curl_easy_getinfo(curl,CURLINFO_RESPONSE_CODE,status)==CURLE_OK;
cleanup:
  curl_easy_cleanup(curl);
#undef OPT
 done:
  strappy_secure_free_string(authorization); curl_slist_free_all(headers);
  if (!ok) { strappy_secure_free_string(b.data); strappy_set_error(error,"ChatGPT secure connection failed. Try again later."); return 0; }
  *body=b.data ? b.data : strappy_string_duplicate("");
  return *body!=NULL;
}
static char *form_fields(const char *const *pairs)
{
  CURL *curl=curl_easy_init(); char *out=strappy_string_duplicate(""); size_t i;
  if (!curl) { free(out); return NULL; }
  for (i=0; pairs[i] && out; i+=2) {
    char *escaped=curl_easy_escape(curl,pairs[i+1],0), *next;
    size_t n;
    if (!escaped) { strappy_secure_free_string(out); out=NULL; break; }
    n=strlen(out)+strlen(pairs[i])+strlen(escaped)+3;
    next=malloc(n);
    if (next) snprintf(next,n,"%s%s%s=%s",out,i ? "&" : "",pairs[i],escaped);
    curl_free(escaped); strappy_secure_free_string(out); out=next;
  }
  curl_easy_cleanup(curl); return out;
}
static int audience_matches(const cJSON *claims, const char *client)
{
  const cJSON *aud=cJSON_GetObjectItemCaseSensitive(claims,"aud"), *v;
  const cJSON *azp=cJSON_GetObjectItemCaseSensitive(claims,"azp");
  int found=0, count=0;
  if (azp && (!cJSON_IsString(azp) || strcmp(azp->valuestring,client))) return 0;
  if (cJSON_IsString(aud)) return !strcmp(aud->valuestring,client);
  if (!cJSON_IsArray(aud)) return 0;
  cJSON_ArrayForEach(v,aud) {
    if (!cJSON_IsString(v)) return 0;
    if (!strcmp(v->valuestring,client)) found=1;
    ++count;
  }
  return found && (count==1 || !strcmp(text(claims,"azp"),client));
}
static EVP_PKEY *jwk_key(const cJSON *jwks, const char *kid)
{
  const cJSON *keys=cJSON_GetObjectItemCaseSensitive(jwks,"keys"), *v, *match=NULL;
  unsigned char *nbytes=NULL,*ebytes=NULL; size_t nl=0,el=0;
  BIGNUM *n=NULL,*e=NULL; RSA *rsa=NULL; EVP_PKEY *key=NULL;
  if (!unique_object(jwks) || !cJSON_IsArray(keys) || cJSON_GetArraySize(keys)>32) return NULL;
  cJSON_ArrayForEach(v,keys) if (!strcmp(text(v,"kid"),kid)) {
    if (match) return NULL;
    match=v;
  }
  if (!match || !unique_object(match) || strcmp(text(match,"kty"),"RSA") ||
      (*text(match,"use") && strcmp(text(match,"use"),"sig")) ||
      (*text(match,"alg") && strcmp(text(match,"alg"),"RS256"))) return NULL;
  nbytes=decode64(text(match,"n"),strlen(text(match,"n")),&nl);
  ebytes=decode64(text(match,"e"),strlen(text(match,"e")),&el);
  if (!nbytes || !ebytes || nl<256 || nl>1024 || !el || el>8) goto done;
  n=BN_bin2bn(nbytes,(int)nl,NULL); e=BN_bin2bn(ebytes,(int)el,NULL);
  rsa=RSA_new(); key=EVP_PKEY_new();
  if (!n || !e || !rsa || !key || BN_num_bits(n)<2048 || !BN_is_odd(e) ||
      BN_num_bits(e)<2 || RSA_set0_key(rsa,n,e,NULL)!=1) goto failed;
  n=NULL; e=NULL;
  if (EVP_PKEY_assign_RSA(key,rsa)!=1) goto failed;
  rsa=NULL; goto done;
failed:
  EVP_PKEY_free(key); key=NULL;
done:
  free(nbytes); free(ebytes); BN_free(n); BN_free(e); RSA_free(rsa); return key;
}
static cJSON *validate_identity(const strappy_chatgpt_configuration *config,
  const char *jwt, const char *client, const char *nonce,
  strappy_chatgpt_cancel cancel, void *context, char **error)
{
  const char *dot1,*dot2; unsigned char *header=NULL,*payload=NULL,*signature=NULL;
  size_t hn=0,pn=0,sn=0; cJSON *h=NULL,*p=NULL,*jwks=NULL;
  char *body=NULL; long status=0; EVP_PKEY *key=NULL; EVP_MD_CTX *md=NULL;
  double now=(double)strappy_unix_milliseconds()/1000.0; int ok=0;
  const cJSON *exp,*nbf;
  if (!bounded(jwt,TOKEN_LIMIT) || !(dot1=strchr(jwt,'.')) ||
      !(dot2=strchr(dot1+1,'.')) || strchr(dot2+1,'.')) goto done;
  header=decode64(jwt,(size_t)(dot1-jwt),&hn);
  payload=decode64(dot1+1,(size_t)(dot2-dot1-1),&pn);
  signature=decode64(dot2+1,strlen(dot2+1),&sn);
  if (!header || !payload || !signature || memchr(header,0,hn) || memchr(payload,0,pn)) goto done;
  h=cJSON_ParseWithOpts((char *)header,NULL,1); p=cJSON_ParseWithOpts((char *)payload,NULL,1);
  if (!unique_object(h) || !unique_object(p) || strcmp(text(h,"alg"),"RS256") ||
      !bounded(text(h,"kid"),256) || cJSON_GetObjectItemCaseSensitive(h,"crit")) goto done;
  if (!http_request(config->jwks_url,NULL,NULL,&body,&status,cancel,context,error) || status!=200) goto done;
  jwks=cJSON_ParseWithOpts(body,NULL,1); key=jwk_key(jwks,text(h,"kid")); md=EVP_MD_CTX_new();
  if (!key || !md || EVP_DigestVerifyInit(md,NULL,EVP_sha256(),NULL,key)!=1 ||
      EVP_DigestVerifyUpdate(md,jwt,(size_t)(dot2-jwt))!=1 ||
      EVP_DigestVerifyFinal(md,signature,sn)!=1) goto done;
  exp=cJSON_GetObjectItemCaseSensitive(p,"exp"); nbf=cJSON_GetObjectItemCaseSensitive(p,"nbf");
  if (strcmp(text(p,"iss"),ISSUER) || !audience_matches(p,client) ||
      !bounded(text(p,"sub"),512) || !cJSON_IsNumber(exp) ||
      !isfinite(exp->valuedouble) || exp->valuedouble<=now ||
      (nbf && (!cJSON_IsNumber(nbf) || !isfinite(nbf->valuedouble) || nbf->valuedouble>now+60)) ||
      (nonce && (strlen(text(p,"nonce"))!=strlen(nonce) ||
        CRYPTO_memcmp(text(p,"nonce"),nonce,strlen(nonce))))) goto done;
  ok=1;
done:
  if (!ok) { strappy_chatgpt_json_destroy(p); p=NULL;
    if (!error || !*error) strappy_set_error(error,"ChatGPT identity validation failed. Check the device clock and sign in again."); }
  if (payload) OPENSSL_cleanse(payload,pn);
  free(header); free(payload); free(signature); strappy_secure_free_string(body);
  strappy_chatgpt_json_destroy(h); strappy_chatgpt_json_destroy(jwks);
  EVP_MD_CTX_free(md); EVP_PKEY_free(key); return p;
}
static int token_credentials(const strappy_chatgpt_configuration *config,
  const char *body, const char *client, const char *subject, const char *nonce,
  const strappy_chatgpt_credentials *old, strappy_chatgpt_credentials *out,
  strappy_chatgpt_cancel cancel, void *context, char **error)
{
  cJSON *v=cJSON_ParseWithOpts(body,NULL,1), *identity=NULL;
  const cJSON *expiry=cJSON_GetObjectItemCaseSensitive(v,"expires_in");
  const char *id=text(v,"id_token"); int ok=0;
  strappy_chatgpt_credentials_init(out);
  if (!unique_object(v) || !bounded(text(v,"access_token"),TOKEN_LIMIT) ||
      !bounded(text(v,"refresh_token"),TOKEN_LIMIT) || strcmp(text(v,"token_type"),"Bearer") ||
      !bounded(text(v,"scope"),4096) || !cJSON_IsNumber(expiry) ||
      !isfinite(expiry->valuedouble) || expiry->valuedouble<1 || expiry->valuedouble>86400) goto done;
  if (*id) {
    identity=validate_identity(config,id,client,nonce,cancel,context,error);
    if (!identity || (subject && *subject && strcmp(subject,text(identity,"sub")))) goto done;
  } else if (!old || nonce) goto done;
  out->client_id=strappy_string_duplicate(client);
  out->subject=strappy_string_duplicate(identity ? text(identity,"sub") : old->subject);
  out->email=strappy_string_duplicate(identity ? text(identity,"email") : old->email);
  out->id_token=strappy_string_duplicate(*id ? id : old->id_token);
  out->access_token=strappy_string_duplicate(text(v,"access_token"));
  out->refresh_token=strappy_string_duplicate(text(v,"refresh_token"));
  out->scope=strappy_string_duplicate(text(v,"scope"));
  out->expires_at_ms=strappy_unix_milliseconds()+(long long)(expiry->valuedouble*1000);
  {
    const cJSON *earliest=cJSON_GetObjectItemCaseSensitive(v,"earliest_refresh_at");
    char *end=NULL;
    double seconds=-1;
    if (cJSON_IsNumber(earliest)) seconds=earliest->valuedouble;
    else if (cJSON_IsString(earliest)) {
      seconds=strtod(earliest->valuestring,&end);
      if (end==earliest->valuestring || *end) seconds=-1;
    }
    if (earliest && !cJSON_IsNull(earliest)) {
      /* Unix seconds, as for token timestamps. If a server adds an unknown
       * representation, conservatively disable proactive early refresh. */
      out->earliest_refresh_at_ms=isfinite(seconds) && seconds>=0 &&
        seconds<9007199254740.0 ? (long long)(seconds*1000) : out->expires_at_ms;
    }
  }
  ok=out->client_id && out->subject && out->email && out->id_token &&
    out->access_token && out->refresh_token && out->scope;
done:
  strappy_chatgpt_json_destroy(identity); strappy_chatgpt_json_destroy(v);
  if (!ok) { strappy_chatgpt_credentials_destroy(out);
    if (!error || !*error) strappy_set_error(error,"ChatGPT returned invalid credentials; the existing connection was not replaced."); }
  return ok;
}
strappy_chatgpt_attempt *strappy_chatgpt_begin(
  const strappy_chatgpt_configuration *config, const char *host_id,
  const strappy_chatgpt_credentials *registration, char **error)
{
  strappy_chatgpt_attempt *a=calloc(1,sizeof(*a)); struct sockaddr_in addr;
  socklen_t size=(socklen_t)sizeof(addr); unsigned char digest[32]; unsigned int digest_n=0;
  char *challenge=NULL,*query=NULL; const char *client;
  const char *pairs[32]; size_t i=0;
  if (!a) return NULL;
  a->listener=-1;
  if (!config || !permitted_url(config->authorize_url) || !bounded(host_id,256)) goto fail;
  a->config=*config;
  client=registration && registration->client_id && *registration->client_id ? registration->client_id : "dynamic_agent_client";
  a->client_id=strappy_string_duplicate(client);
  a->subject=strappy_string_duplicate(registration && registration->subject ? registration->subject : "");
  if (!a->client_id || !a->subject || !bounded(client,512) ||
      !random_hex(a->state) || !random_hex(a->nonce) || !random_hex(a->verifier)) goto fail;
  a->listener=socket(AF_INET,SOCK_STREAM,0);
  memset(&addr,0,sizeof(addr)); addr.sin_family=AF_INET; addr.sin_addr.s_addr=htonl(0x7f000001U);
  if (a->listener<0 || fcntl(a->listener,F_SETFD,FD_CLOEXEC)<0 ||
      fcntl(a->listener,F_SETFL,O_NONBLOCK)<0 ||
      bind(a->listener,(struct sockaddr *)&addr,sizeof(addr)) ||
      listen(a->listener,4) || getsockname(a->listener,(struct sockaddr *)&addr,&size)) goto fail;
  snprintf(a->redirect,sizeof(a->redirect),"http://127.0.0.1:%u/auth/callback",(unsigned)ntohs(addr.sin_port));
  if (EVP_Digest(a->verifier,strlen(a->verifier),digest,&digest_n,EVP_sha256(),NULL)!=1 || digest_n!=32) goto fail;
  challenge=base64url(digest,32); if (!challenge) goto fail;
#define PAIR(k,v) do { pairs[i++]=k; pairs[i++]=v; } while (0)
  PAIR("client_id",client);
  if (!strcmp(client,"dynamic_agent_client")) { PAIR("agent_name_hint","Strappy"); }
  PAIR("ext_agent_host_id",host_id); PAIR("response_type","code");
  PAIR("redirect_uri",a->redirect); PAIR("resource",RESOURCE); PAIR("scope",SCOPES);
  PAIR("state",a->state); PAIR("nonce",a->nonce);
  PAIR("code_challenge_method","S256"); PAIR("code_challenge",challenge);
  /* Explicit reconnect after declined plan permission may request consent. */
  if (registration && registration->client_id && *registration->client_id &&
      registration->scope && *registration->scope && !strappy_chatgpt_has_direct_scope(registration->scope)) {
    PAIR("prompt","consent");
  }
  pairs[i]=NULL; query=form_fields(pairs);
#undef PAIR
  if (query) {
    size_t n=strlen(config->authorize_url)+strlen(query)+2;
    a->url=malloc(n);
    if (a->url) snprintf(a->url,n,"%s?%s",config->authorize_url,query);
  }
  free(query); free(challenge);
  if (!a->url) goto fail;
  a->deadline=strappy_unix_milliseconds()+900000; return a;
fail:
  strappy_chatgpt_attempt_destroy(a);
  strappy_set_error(error,"Could not start ChatGPT browser authorization."); return NULL;
}
const char *strappy_chatgpt_authorization_url(const strappy_chatgpt_attempt *a)
{ return a ? a->url : NULL; }
static cJSON *query_parameters(const char *query)
{
  cJSON *v=cJSON_CreateObject(); CURL *curl=curl_easy_init(); const char *p=query;
  if (!v || !curl) goto fail;
  while (*p) {
    size_t n=strcspn(p,"&"); const char *equals=memchr(p,'=',n);
    char *key=NULL,*value=NULL,*encoded=NULL; int kn=0,vn=0; size_t i;
    if (!equals || n>8192) goto fail;
    encoded=malloc(n+1); if (!encoded) goto fail;
    memcpy(encoded,p,n); encoded[n]=0;
    for (i=0;i<n;++i) if (encoded[i]=='+') encoded[i]=' ';
    key=curl_easy_unescape(curl,encoded,(int)(equals-p),&kn);
    value=curl_easy_unescape(curl,encoded+(equals-p)+1,(int)(p+n-equals-1),&vn);
    OPENSSL_cleanse(encoded,n); free(encoded);
    if (!key || !value || !kn || memchr(key,0,(size_t)kn) || memchr(value,0,(size_t)vn) ||
        cJSON_GetObjectItemCaseSensitive(v,key) || !cJSON_AddStringToObject(v,key,value)) {
      curl_free(key); curl_free(value); goto fail;
    }
    if (value) OPENSSL_cleanse(value,(size_t)vn);
    curl_free(key); curl_free(value); p+=n; if (*p) ++p;
  }
  curl_easy_cleanup(curl); return v;
fail:
  if (curl) curl_easy_cleanup(curl);
  strappy_chatgpt_json_destroy(v); return NULL;
}
static int accept_callback(strappy_chatgpt_attempt *a, const char *url, char **error)
{
  cJSON *v; const char *client,*state; int result=-1; size_t prefix=strlen(a->redirect);
  if (!url || strlen(url)>16384 || strncmp(url,a->redirect,prefix) || url[prefix]!='?' || strchr(url,'#')) {
    strappy_set_error(error,"Paste the complete callback URL for this sign-in attempt."); return -1;
  }
  v=query_parameters(url+prefix+1); state=text(v,"state");
  if (strlen(state)!=64 || CRYPTO_memcmp(state,a->state,64)) {
    strappy_set_error(error,"The callback does not belong to this sign-in attempt."); goto done;
  }
  if (*text(v,"error")) {
    a->used=1;
    strappy_set_error(error,"ChatGPT authorization was declined. Your existing accounts are unchanged."); goto done;
  }
  client=text(v,"client_id");
  if (!strcmp(a->client_id,"dynamic_agent_client")) {
    if (!bounded(client,512) || !strcmp(client,"dynamic_agent_client")) goto invalid;
  } else {
    if (*client && strcmp(client,a->client_id)) goto invalid;
    client=a->client_id;
  }
  if (!bounded(text(v,"code"),8192)) goto invalid;
  {
    char *copy=strappy_string_duplicate(client), *code=strappy_string_duplicate(text(v,"code"));
    if (!copy || !code) { free(copy); strappy_secure_free_string(code); goto invalid; }
    free(a->client_id); a->client_id=copy; a->code=code; result=1;
  }
  goto done;
invalid:
  strappy_set_error(error,"ChatGPT callback is incomplete or changed the selected registration.");
done:
  strappy_chatgpt_json_destroy(v); return result;
}
int strappy_chatgpt_poll(strappy_chatgpt_attempt *a, const char *manual, char **error)
{
  int fd,result=0; char request[17000],*space,*url=NULL; size_t length=0;
  long long deadline;
  if (!a || a->used || a->code || strappy_unix_milliseconds()>a->deadline) {
    strappy_set_error(error,"ChatGPT sign-in expired or has already completed."); return -1;
  }
  if (manual) return accept_callback(a,manual,error);
  fd=accept(a->listener,NULL,NULL);
  if (fd<0) {
    if (errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR) return 0;
    strappy_set_error(error,"The ChatGPT callback listener failed."); return -1;
  }
  if (fd>=FD_SETSIZE || fcntl(fd,F_SETFL,O_NONBLOCK)<0 || fcntl(fd,F_SETFD,FD_CLOEXEC)<0) { close(fd); return 0; }
  deadline=strappy_unix_milliseconds()+1000;
  while (length<sizeof(request)-1 && strappy_unix_milliseconds()<deadline) {
    fd_set set; struct timeval timeout={0,100000}; ssize_t n;
    FD_ZERO(&set); FD_SET(fd,&set);
    if (select(fd+1,&set,NULL,NULL,&timeout)<=0) continue;
    n=recv(fd,request+length,sizeof(request)-1-length,0);
    if (n<=0) break;
    length+=(size_t)n; request[length]=0;
    if (strstr(request,"\r\n\r\n")) break;
  }
  request[length]=0;
  if (!strncmp(request,"GET /auth/callback?",19) && (space=strchr(request+4,' '))!=NULL &&
      !strncmp(space," HTTP/1.",8) && strstr(request,"\r\n\r\n")) {
    *space=0;
    {
      size_t n=strlen(a->redirect)+strlen(request+4)+1;
      url=malloc(n);
      if (url) snprintf(url,n,"%s%s",a->redirect,request+18);
    }
    if (url) result=accept_callback(a,url,error);
  }
  {
    const char *response=result==1 ?
      "HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\nCache-Control: no-store\r\nConnection: close\r\n\r\nReturn to Strappy to finish connecting ChatGPT.\n" :
      "HTTP/1.0 400 Bad Request\r\nContent-Type: text/plain\r\nCache-Control: no-store\r\nConnection: close\r\n\r\nInvalid or expired sign-in callback.\n";
    (void)strappy_ipc_platform_send(fd,response,strlen(response));
  }
  close(fd); strappy_secure_free_string(url); OPENSSL_cleanse(request,sizeof(request));
  /* Ignore unsolicited invalid requests; only validated denial terminates. */
  if (result<0 && !a->used) { if (error) { free(*error); *error=NULL; } return 0; }
  return result;
}
int strappy_chatgpt_exchange(strappy_chatgpt_attempt *a,
  strappy_chatgpt_credentials *out, strappy_chatgpt_cancel cancel, void *context, char **error)
{
  char *form,*body=NULL; long status=0; int ok;
  const char *pairs[]={"grant_type","authorization_code","client_id",a ? a->client_id : "",
    "code",a && a->code ? a->code : "","code_verifier",a ? a->verifier : "",
    "redirect_uri",a ? a->redirect : "","resource",RESOURCE,NULL};
  if (!a || a->used || !a->code) return 0;
  a->used=1; form=form_fields(pairs);
  ok=form && http_request(a->config.token_url,form,NULL,&body,&status,cancel,context,error) && status==200 &&
    token_credentials(&a->config,body,a->client_id,a->subject,a->nonce,NULL,out,cancel,context,error);
  strappy_secure_free_string(form); strappy_secure_free_string(body);
  if (!ok && (!error || !*error)) strappy_set_error(error,"ChatGPT code exchange failed. Start a new sign-in.");
  return ok;
}
void strappy_chatgpt_attempt_destroy(strappy_chatgpt_attempt *a)
{
  if (!a) return;
  if (a->listener>=0) close(a->listener);
  strappy_secure_free_string(a->url); strappy_secure_free_string(a->code);
  free(a->client_id); free(a->subject); OPENSSL_cleanse(a,sizeof(*a)); free(a);
}
int strappy_chatgpt_refresh(const strappy_chatgpt_configuration *config,
  const strappy_chatgpt_credentials *old, strappy_chatgpt_credentials *out,
  int *terminal, char **error)
{
  const char *pairs[]={"grant_type","refresh_token","client_id",old->client_id,
    "refresh_token",old->refresh_token,"resource",RESOURCE,NULL};
  char *form=NULL,*body=NULL; long status=0; int ok=0;
  *terminal=0; strappy_chatgpt_credentials_init(out);
  if (old->earliest_refresh_at_ms > strappy_unix_milliseconds()) {
    strappy_set_error(error,"ChatGPT renewal is not yet permitted. Credentials were preserved; retry later.");
    return 0;
  }
  if (!bounded(old->client_id,512) || !strcmp(old->client_id,"dynamic_agent_client") ||
      !bounded(old->refresh_token,TOKEN_LIMIT) || !bounded(old->subject,512)) goto done;
  form=form_fields(pairs);
  if (!form || !http_request(config->token_url,form,NULL,&body,&status,NULL,NULL,error)) goto done;
  if (status==200) ok=token_credentials(config,body,old->client_id,old->subject,NULL,old,out,NULL,NULL,error);
  else if (status==400 || status==401) {
    cJSON *v=cJSON_Parse(body); const char *code=text(v,"error");
    *terminal=!strcmp(code,"invalid_grant") || !strcmp(code,"invalid_refresh_token") ||
      !strcmp(code,"token_expired") || !strcmp(code,"refresh_token_expired") ||
      !strcmp(code,"refresh_token_invalidated") || !strcmp(code,"refresh_token_reused");
    strappy_chatgpt_json_destroy(v);
  }
done:
  strappy_secure_free_string(form); strappy_secure_free_string(body);
  if (!ok && (!error || !*error)) strappy_set_error(error,*terminal ?
    "ChatGPT authorization expired or was revoked. Sign in again." :
    "ChatGPT refresh failed. Credentials were preserved; try again later.");
  return ok;
}
int strappy_chatgpt_revoke(const strappy_chatgpt_configuration *config,
  const strappy_chatgpt_credentials *c, char **error)
{
  const char *pairs[]={"token",c->refresh_token,"token_type_hint","refresh_token",
    "client_id",c->client_id,NULL};
  char *form,*body=NULL; long status=0; int ok;
  if (!c->refresh_token || !*c->refresh_token) return 1;
  form=form_fields(pairs);
  ok=form && http_request(config->revoke_url,form,NULL,&body,&status,NULL,NULL,error) && status==200;
  strappy_secure_free_string(form); strappy_secure_free_string(body);
  if (!ok && (!error || !*error)) strappy_set_error(error,"Remote sign-out was not confirmed. Retry or disconnect Strappy in ChatGPT Settings.");
  return ok;
}
int strappy_chatgpt_fetch_models(const strappy_chatgpt_configuration *config,
  const char *token, char **json, char **error)
{
  long status=0;
  if (!http_request(config->models_url,NULL,token,json,&status,NULL,NULL,error)) return 0;
  if (status==200) return 1;
  strappy_secure_free_string(*json); *json=NULL;
  strappy_set_error(error,"Could not load models for this ChatGPT account. Try refreshing or signing in again."); return 0;
}

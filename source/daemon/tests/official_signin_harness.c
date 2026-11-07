/* Offline only. Synthetic credentials and an ephemeral signing key; no OpenAI
 * calls, browser automation, user Keychain access, or credential files. */
#include "strappy_chatgpt_signin.h"
#include "strappy_core.h"
#include "XPFoundation/strappy_ipc_platform.h"
#include <curl/curl.h>
#include <openssl/evp.h>
#include <openssl/rsa.h>
#include <arpa/inet.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"official_signin_harness: FAIL line %d\n",__LINE__); exit(1); } } while (0)
static EVP_PKEY *signing_key;
static char *jwks;
static const char *scope="openid profile email offline_access resource.invoke chatgpt.tokens.use.direct";
static char *encode(const unsigned char *bytes,size_t n)
{
  char *out=malloc(4*((n+2)/3)+1); size_t i;
  CHECK(out); CHECK(EVP_EncodeBlock((unsigned char *)out,bytes,(int)n)>0);
  for (i=0;out[i];++i) {
    if (out[i]=='+') out[i]='-'; if (out[i]=='/') out[i]='_';
    if (out[i]=='=') { out[i]=0; break; }
  }
  return out;
}
static void create_signer(void)
{
  EVP_PKEY_CTX *ctx=EVP_PKEY_CTX_new_id(EVP_PKEY_RSA,NULL);
  RSA *rsa; const BIGNUM *n,*e; unsigned char bytes[512]; char *nn,*ee;
  cJSON *root=cJSON_CreateObject(),*keys=cJSON_CreateArray(),*key=cJSON_CreateObject();
  CHECK(ctx && EVP_PKEY_keygen_init(ctx)==1 && EVP_PKEY_CTX_set_rsa_keygen_bits(ctx,2048)==1);
  CHECK(EVP_PKEY_keygen(ctx,&signing_key)==1); EVP_PKEY_CTX_free(ctx);
  rsa=EVP_PKEY_get1_RSA(signing_key); CHECK(rsa); RSA_get0_key(rsa,&n,&e,NULL);
  nn=encode(bytes,(size_t)BN_bn2bin(n,bytes)); ee=encode(bytes,(size_t)BN_bn2bin(e,bytes));
  CHECK(cJSON_AddStringToObject(key,"kid","fixture") && cJSON_AddStringToObject(key,"kty","RSA") &&
    cJSON_AddStringToObject(key,"alg","RS256") && cJSON_AddStringToObject(key,"use","sig") &&
    cJSON_AddStringToObject(key,"n",nn) && cJSON_AddStringToObject(key,"e",ee));
  CHECK(cJSON_AddItemToArray(keys,key) && cJSON_AddItemToObject(root,"keys",keys));
  jwks=cJSON_PrintUnformatted(root); CHECK(jwks);
  cJSON_Delete(root); free(nn); free(ee); RSA_free(rsa);
}
static char *parameter(const char *query,const char *key)
{
  const char *p=strchr(query,'?'); CURL *curl=curl_easy_init(); char *result=NULL;
  if (p) ++p; else p=query;
  while (*p) {
    size_t n=strcspn(p,"&");
    if (n>strlen(key) && !strncmp(p,key,strlen(key)) && p[strlen(key)]=='=') {
      char *tmp=malloc(n+1); size_t i; char *decoded; int length;
      CHECK(tmp); memcpy(tmp,p,n); tmp[n]=0;
      for (i=0;i<n;++i) if (tmp[i]=='+') tmp[i]=' ';
      decoded=curl_easy_unescape(curl,tmp+strlen(key)+1,0,&length);
      (void)length; result=strappy_string_duplicate(decoded); curl_free(decoded); free(tmp); break;
    }
    p+=n; if (*p) ++p;
  }
  curl_easy_cleanup(curl); return result;
}
static char *id_token(const char *nonce,int variant)
{
  cJSON *p=cJSON_CreateObject(); char *payload,*h,*b,*input,*signature,*jwt;
  unsigned char sig[512]; size_t sn=sizeof(sig); EVP_MD_CTX *ctx=EVP_MD_CTX_new();
  const char *header="{\"alg\":\"RS256\",\"kid\":\"fixture\"}";
  CHECK(cJSON_AddStringToObject(p,"iss",variant==2 ? "https://wrong.example" : "https://auth.openai.com"));
  CHECK(cJSON_AddStringToObject(p,"aud",variant==3 ? "wrong-client" : "oaiapp_fixture"));
  CHECK(cJSON_AddStringToObject(p,"sub",variant==6 ? "another-user" : "fixture-user"));
  if (variant==9) CHECK(cJSON_AddStringToObject(p,"azp","wrong-client"));
  CHECK(cJSON_AddStringToObject(p,"email","fixture@example.invalid"));
  CHECK(cJSON_AddStringToObject(p,"nonce",variant==5 ? "wrong-nonce" : nonce));
  CHECK(cJSON_AddNumberToObject(p,"exp",(double)time(NULL)+(variant==4 ? -60 : 3600)));
  payload=cJSON_PrintUnformatted(p); cJSON_Delete(p); CHECK(payload);
  h=encode((const unsigned char *)header,strlen(header)); b=encode((const unsigned char *)payload,strlen(payload));
  input=malloc(strlen(h)+strlen(b)+2); CHECK(input); sprintf(input,"%s.%s",h,b);
  CHECK(ctx && EVP_DigestSignInit(ctx,NULL,EVP_sha256(),NULL,signing_key)==1 &&
    EVP_DigestSignUpdate(ctx,input,strlen(input))==1 && EVP_DigestSignFinal(ctx,sig,&sn)==1);
  if (variant==1) sig[0]^=1;
  signature=encode(sig,sn); jwt=malloc(strlen(input)+strlen(signature)+2); CHECK(jwt);
  sprintf(jwt,"%s.%s",input,signature);
  free(payload); free(h); free(b); free(input); free(signature); EVP_MD_CTX_free(ctx); return jwt;
}
static int listener(unsigned short *port)
{
  struct sockaddr_in addr; socklen_t length=(socklen_t)sizeof(addr); int fd=socket(AF_INET,SOCK_STREAM,0);
  CHECK(fd>=0); memset(&addr,0,sizeof(addr)); addr.sin_family=AF_INET; addr.sin_addr.s_addr=htonl(0x7f000001U);
  CHECK(!bind(fd,(struct sockaddr *)&addr,sizeof(addr)) && !listen(fd,4));
  CHECK(!getsockname(fd,(struct sockaddr *)&addr,&length)); *port=ntohs(addr.sin_port); return fd;
}
static int send_all(int fd,const char *bytes)
{
  size_t left=strlen(bytes);
  while (left) { ssize_t n=strappy_ipc_platform_send(fd,bytes,left); if (n<=0) return 0; bytes+=n; left-=(size_t)n; }
  return 1;
}
static void server(int fd,const char *token,const char *challenge,const char *redirect,int count,int status)
{
  int i;
  alarm(40);
  for (i=0;i<count;++i) {
    int peer=accept(fd,NULL,NULL); char request[32768],header[256]; size_t n=0,expected=0;
    char *body=NULL; const char *response;
    CHECK(peer>=0);
    while (n<sizeof(request)-1) {
      ssize_t got=recv(peer,request+n,sizeof(request)-1-n,0); CHECK(got>0);
      n+=(size_t)got; request[n]=0; body=strstr(request,"\r\n\r\n");
      if (body) {
        const char *length=strstr(request,"Content-Length:");
        body+=4; expected=length ? (size_t)strtoul(length+15,NULL,10) : 0;
        if (n-(size_t)(body-request)>=expected) break;
      }
    }
    CHECK(body);
    if (!strncmp(request,"GET /jwks ",10)) response=jwks;
    else if (!strncmp(request,"GET /models ",12)) {
      CHECK(strstr(request,"Authorization: Bearer synthetic-access"));
      response="{\"models\":[{\"slug\":\"fixture-model\",\"display_name\":\"Fixture\",\"visibility\":\"list\"}]}";
    } else {
      char *client=parameter(body,"client_id"); CHECK(client && !strcmp(client,"oaiapp_fixture")); free(client);
      if (challenge) {
        char *verifier=parameter(body,"code_verifier"),*uri=parameter(body,"redirect_uri"),*got_challenge;
        unsigned char digest[32]; unsigned int dl=0;
        CHECK(verifier && uri && !strcmp(uri,redirect));
        CHECK(EVP_Digest(verifier,strlen(verifier),digest,&dl,EVP_sha256(),NULL)==1 && dl==32);
        got_challenge=encode(digest,32); CHECK(!strcmp(got_challenge,challenge));
        CHECK(strstr(body,"grant_type=authorization_code"));
        free(verifier); free(uri); free(got_challenge);
      }
      response=token;
    }
    snprintf(header,sizeof(header),"HTTP/1.0 %d Test\r\nContent-Type: application/json\r\nContent-Length: %lu\r\nConnection: close\r\n\r\n",status,(unsigned long)strlen(response));
    CHECK(send_all(peer,header) && send_all(peer,response)); close(peer);
  }
  close(fd); _exit(0);
}
static void wait_child(pid_t child)
{ int status; CHECK(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==0); }
static void configure(strappy_chatgpt_configuration *config,unsigned short port,char urls[4][128])
{
  strappy_chatgpt_default_configuration(config);
  snprintf(urls[0],128,"http://127.0.0.1:%u/token",(unsigned)port);
  snprintf(urls[1],128,"http://127.0.0.1:%u/jwks",(unsigned)port);
  snprintf(urls[2],128,"http://127.0.0.1:%u/revoke",(unsigned)port);
  snprintf(urls[3],128,"http://127.0.0.1:%u/models",(unsigned)port);
  config->token_url=urls[0]; config->jwks_url=urls[1]; config->revoke_url=urls[2]; config->models_url=urls[3];
}
static void login_case(int variant)
{
  strappy_chatgpt_configuration config; strappy_chatgpt_credentials old,out;
  strappy_chatgpt_attempt *attempt; unsigned short port; char urls[4][128];
  int fd=listener(&port),ok; pid_t child; cJSON *response=cJSON_CreateObject();
  char *host=strappy_chatgpt_new_host_id(),*nonce,*state,*redirect,*challenge,*jwt,*json,*callback,*error=NULL;
  strappy_chatgpt_credentials_init(&old); strappy_chatgpt_credentials_init(&out);
  configure(&config,port,urls);
  if (variant==6 || variant==8) { old.client_id=strappy_string_duplicate("oaiapp_fixture"); old.subject=strappy_string_duplicate("fixture-user"); }
  attempt=strappy_chatgpt_begin(&config,host,&old,&error); CHECK(attempt && !error);
  nonce=parameter(strappy_chatgpt_authorization_url(attempt),"nonce");
  state=parameter(strappy_chatgpt_authorization_url(attempt),"state");
  redirect=parameter(strappy_chatgpt_authorization_url(attempt),"redirect_uri");
  challenge=parameter(strappy_chatgpt_authorization_url(attempt),"code_challenge");
  CHECK(nonce && state && redirect && challenge && !strncmp(redirect,"http://127.0.0.1:",17));
  if (variant==6 || variant==8) CHECK(!strstr(strappy_chatgpt_authorization_url(attempt),"dynamic_agent_client") && !strstr(strappy_chatgpt_authorization_url(attempt),"agent_name_hint"));
  else CHECK(strstr(strappy_chatgpt_authorization_url(attempt),"agent_name_hint=Strappy"));
  callback=malloc(strlen(redirect)+256); CHECK(callback);
  sprintf(callback,"%s?code=synthetic-code&state=wrong&client_id=oaiapp_fixture",redirect);
  CHECK(strappy_chatgpt_poll(attempt,callback,&error)==-1); free(error); error=NULL;
  sprintf(callback,"%s?code=synthetic-code&state=%s&state=%s&client_id=oaiapp_fixture",redirect,state,state);
  CHECK(strappy_chatgpt_poll(attempt,callback,&error)==-1); free(error); error=NULL;
  sprintf(callback,"%s?code=synthetic-code&state=%s&client_id=oaiapp_fixture",redirect,state);
  CHECK(strappy_chatgpt_poll(attempt,callback,&error)==1);
  jwt=id_token(nonce,variant);
  CHECK(cJSON_AddStringToObject(response,"access_token","synthetic-access") &&
    cJSON_AddStringToObject(response,"refresh_token","synthetic-refresh") &&
    cJSON_AddStringToObject(response,"token_type","Bearer") &&
    cJSON_AddStringToObject(response,"id_token",jwt) && cJSON_AddNumberToObject(response,"expires_in",3600) &&
    cJSON_AddStringToObject(response,"scope",variant==7 ? "openid profile email" : scope));
  json=cJSON_PrintUnformatted(response); CHECK(json);
  child=fork(); CHECK(child>=0); if (!child) server(fd,json,challenge,redirect,2,200);
  close(fd); ok=strappy_chatgpt_exchange(attempt,&out,NULL,NULL,&error); wait_child(child);
  CHECK(ok==(variant==0 || variant==7 || variant==8));
  if (ok) {
    CHECK(!strcmp(out.client_id,"oaiapp_fixture") && !strcmp(out.subject,"fixture-user"));
    CHECK(strappy_chatgpt_has_direct_scope(out.scope)==(variant!=7));
    CHECK(!strappy_chatgpt_exchange(attempt,&old,NULL,NULL,&error));
  } else CHECK(error && !out.access_token);
  free(error); free(callback); free(nonce); free(state); free(redirect); free(challenge); free(host); free(jwt);
  free(json); cJSON_Delete(response); strappy_chatgpt_attempt_destroy(attempt);
  strappy_chatgpt_credentials_destroy(&out); strappy_chatgpt_credentials_destroy(&old);
}
static void refresh_case(int status,const char *body,int expected_terminal)
{
  strappy_chatgpt_configuration config; strappy_chatgpt_credentials old,out;
  unsigned short port; char urls[4][128]; int fd=listener(&port),terminal=0,ok;
  pid_t child; char *error=NULL;
  strappy_chatgpt_credentials_init(&old); strappy_chatgpt_credentials_init(&out);
  old.client_id=strappy_string_duplicate("oaiapp_fixture"); old.subject=strappy_string_duplicate("fixture-user");
  old.refresh_token=strappy_string_duplicate("old-refresh"); old.id_token=strappy_string_duplicate("retained-id-token");
  old.email=strappy_string_duplicate("fixture@example.invalid");
  configure(&config,port,urls);
  old.earliest_refresh_at_ms=strappy_unix_milliseconds()+60000;
  CHECK(!strappy_chatgpt_refresh(&config,&old,&out,&terminal,&error) && !terminal && error);
  free(error); error=NULL; old.earliest_refresh_at_ms=0;
  child=fork(); CHECK(child>=0); if (!child) server(fd,body,NULL,NULL,1,status);
  close(fd); ok=strappy_chatgpt_refresh(&config,&old,&out,&terminal,&error); wait_child(child);
  CHECK(terminal==expected_terminal && ok==(status==200));
  if (ok) CHECK(!strcmp(out.refresh_token,"replacement-refresh") &&
    !strcmp(out.subject,old.subject) && out.earliest_refresh_at_ms==1000);
  CHECK(!strcmp(old.refresh_token,"old-refresh"));
  free(error); strappy_chatgpt_credentials_destroy(&old); strappy_chatgpt_credentials_destroy(&out);
}
static void callback_case(void)
{
  strappy_chatgpt_configuration config; strappy_chatgpt_attempt *attempt;
  char *host=strappy_chatgpt_new_host_id(),*uri,*state,*error=NULL; pid_t child;
  int result=0,i; unsigned port=0;
  strappy_chatgpt_default_configuration(&config);
  attempt=strappy_chatgpt_begin(&config,host,NULL,&error); CHECK(attempt);
  uri=parameter(strappy_chatgpt_authorization_url(attempt),"redirect_uri"); state=parameter(strappy_chatgpt_authorization_url(attempt),"state");
  CHECK(sscanf(uri,"http://127.0.0.1:%u/",&port)==1);
  child=fork(); CHECK(child>=0);
  if (!child) {
    int fd=socket(AF_INET,SOCK_STREAM,0); struct sockaddr_in addr; char request[512],reply[512];
    alarm(10); memset(&addr,0,sizeof(addr)); addr.sin_family=AF_INET; addr.sin_addr.s_addr=htonl(0x7f000001U); addr.sin_port=htons((unsigned short)port);
    CHECK(!connect(fd,(struct sockaddr *)&addr,sizeof(addr)));
    snprintf(request,sizeof(request),"GET /auth/callback?code=fixture&state=%s&client_id=oaiapp_fixture HTTP/1.0\r\nHost: 127.0.0.1\r\n\r\n",state);
    CHECK(send_all(fd,request) && recv(fd,reply,sizeof(reply),0)>0); close(fd); _exit(0);
  }
  for (i=0;i<100 && !result;++i) { struct timespec pause={0,10000000}; result=strappy_chatgpt_poll(attempt,NULL,&error); nanosleep(&pause,NULL); }
  CHECK(result==1); wait_child(child);
  strappy_chatgpt_attempt_destroy(attempt); free(uri); free(state); free(host); free(error);
}
int main(void)
{
  int i;
  CHECK(curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK);
  alarm(180);
  create_signer(); callback_case();
  for (i=0;i<10;++i) login_case(i);
  refresh_case(200,"{\"access_token\":\"new-access\",\"refresh_token\":\"replacement-refresh\",\"scope\":\"chatgpt.tokens.use.direct\",\"token_type\":\"Bearer\",\"expires_in\":3600,\"earliest_refresh_at\":1}",0);
  refresh_case(400,"{\"error\":\"invalid_grant\"}",1);
  refresh_case(503,"{\"error\":\"temporarily_unavailable\"}",0);
  CHECK(!strappy_chatgpt_has_direct_scope("not.chatgpt.tokens.use.direct") &&
    !strappy_chatgpt_has_direct_scope("chatgpt.tokens.use.direct.extra"));
  EVP_PKEY_free(signing_key); free(jwks); curl_global_cleanup();
  puts("official_signin_harness: PASS (offline callback, PKCE, signed identity, rejection, registration reuse, scopes, rotation, recovery)");
  return 0;
}

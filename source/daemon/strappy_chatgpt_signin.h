#ifndef STRAPPY_CHATGPT_SIGNIN_H
#define STRAPPY_CHATGPT_SIGNIN_H

#include "cJSON.h"

/* Official public-client Sign in with ChatGPT. Daemon-only; all returned
 * strings/credentials are owned by the caller. No token may cross UI IPC.
 * One worker owns an attempt; cancel it before destroying it. Configuration
 * and CA setup happen before workers start. HTTPS is mandatory in production. */
typedef int (*strappy_chatgpt_cancel)(void *context);
typedef struct strappy_chatgpt_configuration {
  const char *authorize_url;
  const char *token_url;
  const char *jwks_url;
  const char *revoke_url;
  const char *models_url;
} strappy_chatgpt_configuration;

typedef struct strappy_chatgpt_credentials {
  char *client_id;
  char *subject;
  char *email;
  char *id_token;
  char *access_token;
  char *refresh_token;
  char *scope;
  long long expires_at_ms;
  long long earliest_refresh_at_ms;
} strappy_chatgpt_credentials;

typedef struct strappy_chatgpt_attempt strappy_chatgpt_attempt;

void strappy_chatgpt_default_configuration(strappy_chatgpt_configuration *config);
int strappy_chatgpt_set_cainfo(const char *path, char **error);
/* UUIDv4 host URI, generated once and persisted before authorization. */
char *strappy_chatgpt_new_host_id(void);
void strappy_chatgpt_credentials_init(strappy_chatgpt_credentials *credentials);
void strappy_chatgpt_credentials_destroy(strappy_chatgpt_credentials *credentials);
void strappy_chatgpt_json_destroy(cJSON *value);
cJSON *strappy_chatgpt_credentials_json(const strappy_chatgpt_credentials *value);
int strappy_chatgpt_credentials_read(const cJSON *json,
  strappy_chatgpt_credentials *value);
int strappy_chatgpt_has_direct_scope(const char *scope);

/* Opens an ephemeral IPv4 loopback port before returning the authorization
 * URL. A saved registration may omit tokens after sign-out but retains its
 * client_id and verified subject. No id_token_hint is put in the public URL. */
strappy_chatgpt_attempt *strappy_chatgpt_begin(
  const strappy_chatgpt_configuration *config, const char *host_id,
  const strappy_chatgpt_credentials *registration, char **error);
const char *strappy_chatgpt_authorization_url(const strappy_chatgpt_attempt *attempt);
/* Returns 1 for a validated callback, 0 while waiting, -1 for an error.
 * manual_url, when supplied, must be the full exact loopback callback URL.
 * A malformed callback does not consume the pending authorization. */
int strappy_chatgpt_poll(strappy_chatgpt_attempt *attempt,
  const char *manual_url, char **error);
int strappy_chatgpt_exchange(strappy_chatgpt_attempt *attempt,
  strappy_chatgpt_credentials *out, strappy_chatgpt_cancel cancel,
  void *context, char **error);
void strappy_chatgpt_attempt_destroy(strappy_chatgpt_attempt *attempt);

/* Refresh must run under the account's credential lock. Do not abandon a
 * successful rotating refresh on UI cancellation: persist the replacement
 * before allowing sign-out or another refresh. terminal is set only for an
 * unusable refresh token, never for transport or temporary server errors. */
int strappy_chatgpt_refresh(const strappy_chatgpt_configuration *config,
  const strappy_chatgpt_credentials *old, strappy_chatgpt_credentials *out,
  int *terminal, char **error);
int strappy_chatgpt_revoke(const strappy_chatgpt_configuration *config,
  const strappy_chatgpt_credentials *credentials, char **error);
int strappy_chatgpt_fetch_models(const strappy_chatgpt_configuration *config,
  const char *access_token, char **json, char **error);

#endif

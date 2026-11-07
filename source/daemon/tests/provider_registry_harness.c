#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../shared/strappy_core.h"
#include "../../shared/strappy_provider.h"

static int harness_definition_is_complete(
  const strappy_provider_definition *definition)
{
  return (definition != NULL) &&
    (definition->provider_id != NULL) &&
    (definition->display_name != NULL) &&
    (definition->operations != NULL) &&
    (definition->operations->is_available != NULL) &&
    (definition->operations->validate_endpoint != NULL) &&
    (definition->operations->supports_hosted_tool != NULL) &&
    (definition->operations->response_is_plan_limit != NULL);
}

int main(void)
{
  static const char *invalid_other_endpoints[] = {
    "relative/responses",
    "ftp://example.test/responses",
    "https:///responses",
    "https://example.test/line\nbreak"
  };
  const strappy_provider_definition *openrouter;
  const strappy_provider_definition *chatgpt;
  const strappy_provider_definition *other;
  strappy_provider_kind parsed;
  char *endpoint;
  char *price;
  char *error;
  long long integer_value;
  size_t index;
  int ok;

  error = NULL;
  price = NULL;
  strappy_secure_free_string(NULL);
  strappy_secure_free_string(strappy_string_duplicate("credential"));
  ok = (strappy_provider_count() == 4U) &&
    (strappy_unix_milliseconds() > 0LL) &&
    strappy_provider_registry_is_complete(&error);
  for (index = 0U; ok && (index < strappy_provider_count()); index++) {
    ok = harness_definition_is_complete(strappy_provider_at(index));
  }

  openrouter = strappy_provider_find(STRAPPY_PROVIDER_OPENROUTER);
  chatgpt = strappy_provider_find(STRAPPY_PROVIDER_OPENAI_CHATGPT);
  other = strappy_provider_find(STRAPPY_PROVIDER_OTHER);
  ok = ok && (openrouter != NULL) && (chatgpt != NULL) && (other != NULL) &&
    (strcmp(other->display_name, "Custom") == 0) &&
    (strappy_provider_find("unknown") == NULL) &&
    (strappy_provider_for_kind(STRAPPY_PROVIDER_KIND_UNKNOWN) == NULL) &&
    !strappy_provider_parse("unknown", &parsed) &&
    strappy_provider_parse(STRAPPY_PROVIDER_OTHER, &parsed) &&
    (parsed == STRAPPY_PROVIDER_KIND_OTHER);

  ok = ok &&
    (openrouter->catalog_kind == STRAPPY_PROVIDER_CATALOG_REMOTE_ACCOUNT) &&
    strappy_provider_has_catalog_operation(openrouter) &&
    strappy_provider_supports_hosted_tool(openrouter,
                                         "openrouter:web_search") &&
    strappy_provider_supports_hosted_tool(openrouter,
                                         "openrouter:web_fetch") &&
    !strappy_provider_supports_hosted_tool(openrouter, "web_search") &&
    (chatgpt->catalog_kind == STRAPPY_PROVIDER_CATALOG_BUNDLED) &&
    strappy_provider_has_catalog_operation(chatgpt) &&
    strappy_provider_supports_hosted_tool(chatgpt, "web_search") &&
    !strappy_provider_supports_hosted_tool(chatgpt,
                                          "openrouter:web_search");

  ok = ok &&
    (strappy_provider_account_missing_required_fields(
      openrouter, "OpenRouter", NULL, 0) ==
      STRAPPY_PROVIDER_ACCOUNT_MISSING_CREDENTIAL) &&
    (strappy_provider_account_missing_required_fields(
      openrouter, "OpenRouter", NULL, 1) == 0U) &&
    (strappy_provider_account_missing_required_fields(
      chatgpt, "ChatGPT", NULL, 0) ==
      STRAPPY_PROVIDER_ACCOUNT_MISSING_CREDENTIAL) &&
    (strappy_provider_account_missing_required_fields(
      other, "Other", NULL, 0) ==
      STRAPPY_PROVIDER_ACCOUNT_MISSING_ENDPOINT) &&
    (strappy_provider_account_missing_required_fields(
      other, "Other", "https://example.test/v1/responses", 0) == 0U) &&
    (strappy_provider_account_missing_required_fields(
      NULL, NULL, NULL, 0) ==
      (STRAPPY_PROVIDER_ACCOUNT_MISSING_PROVIDER |
       STRAPPY_PROVIDER_ACCOUNT_MISSING_DISPLAY_NAME));

  ok = ok &&
    strappy_provider_parse_optional_positive_integer("", &integer_value) &&
    (integer_value == 0LL) &&
    strappy_provider_parse_optional_positive_integer("14286", &integer_value) &&
    (integer_value == 14286LL) &&
    !strappy_provider_parse_optional_positive_integer("0", &integer_value) &&
    !strappy_provider_parse_optional_positive_integer("12x", &integer_value) &&
    !strappy_provider_parse_optional_positive_integer("9223372036854775808",
                                                       &integer_value) &&
    strappy_provider_price_per_million_to_per_token("1.25", &price) &&
    (price != NULL) && (strcmp(price, "1.2500000000000001e-06") == 0);
  free(price);
  price = NULL;
  ok = ok &&
    strappy_provider_price_per_million_to_per_token("", &price) &&
    (price == NULL) &&
    !strappy_provider_price_per_million_to_per_token("-1", &price) &&
    !strappy_provider_price_per_million_to_per_token("nan", &price) &&
    !strappy_provider_price_per_million_to_per_token("1 USD", &price);
  free(price);
  price = NULL;

  /* The minimal provider is intentionally manual and generic. Its operation
   * table must advertise neither a catalog operation nor hosted tools. */
  ok = ok &&
    (other->credential_kind == STRAPPY_PROVIDER_CREDENTIAL_OPTIONAL_BEARER) &&
    (other->catalog_kind == STRAPPY_PROVIDER_CATALOG_MANUAL) &&
    (other->request_profile == STRAPPY_PROVIDER_REQUEST_GENERIC_RESPONSES) &&
    (other->response_transport == STRAPPY_PROVIDER_TRANSPORT_JSON) &&
    (other->billing_kind == STRAPPY_PROVIDER_BILLING_UNKNOWN) &&
    (other->default_responses_endpoint == NULL) &&
    other->requires_endpoint_override &&
    !strappy_provider_has_catalog_operation(other) &&
    !strappy_provider_supports_hosted_tool(other, "web_search") &&
    !strappy_provider_supports_hosted_tool(other,
                                          "openrouter:web_search");

  endpoint = strappy_provider_definition_responses_endpoint(
    other,
    "https://example.test/v1/responses",
    &error);
  ok = ok && (endpoint != NULL) &&
    (strcmp(endpoint, "https://example.test/v1/responses") == 0);
  free(endpoint);
  endpoint = strappy_provider_definition_responses_endpoint(
    other,
    "http://192.168.0.120:11434/v1/responses",
    &error);
  ok = ok && (endpoint != NULL) &&
    (strcmp(endpoint, "http://192.168.0.120:11434/v1/responses") == 0);
  free(endpoint);
  endpoint = strappy_provider_definition_responses_endpoint(other,
                                                             NULL,
                                                             &error);
  ok = ok && (endpoint == NULL) && (error != NULL);
  free(error);
  free(price);
  error = NULL;
  for (index = 0U;
       ok && (index < (sizeof(invalid_other_endpoints) /
                       sizeof(invalid_other_endpoints[0])));
       index++) {
    endpoint = strappy_provider_definition_responses_endpoint(
      other,
      invalid_other_endpoints[index],
      &error);
    ok = (endpoint == NULL) && (error != NULL) &&
      (strstr(error, invalid_other_endpoints[index]) == NULL);
    free(endpoint);
    free(error);
    error = NULL;
  }
  free(error);

  error = NULL;
  endpoint = strappy_provider_definition_responses_endpoint(
    openrouter,
    "http://router.example.test/v1/responses",
    &error);
  ok = ok && (endpoint == NULL) && (error != NULL) &&
    (strstr(error, "absolute HTTPS URL") != NULL);
  free(endpoint);
  free(error);

  error = NULL;
  endpoint = strappy_provider_definition_responses_endpoint(
    chatgpt,
    "http://chatgpt.example.test/v1/responses",
    &error);
  ok = ok && (endpoint == NULL) && (error != NULL);
  free(endpoint);
  free(error);

  {
    const strappy_provider_definition *official=strappy_provider_find(STRAPPY_PROVIDER_OPENAI_OFFICIAL);
    ok=ok && official && official->credential_kind==STRAPPY_PROVIDER_CREDENTIAL_OAUTH_BROWSER &&
      official->request_profile==STRAPPY_PROVIDER_REQUEST_CHATGPT_DIRECT &&
      official->response_transport==STRAPPY_PROVIDER_TRANSPORT_SSE &&
      official->catalog_kind==STRAPPY_PROVIDER_CATALOG_REMOTE_ACCOUNT &&
      !official->allows_endpoint_override &&
      !strcmp(official->default_responses_endpoint,"https://api.openai.com/v1/responses");
  }
  if (!ok) {
    fprintf(stderr, "Provider registry harness failed.\n");
    return 1;
  }
  printf("Provider registry harness passed.\n");
  return 0;
}

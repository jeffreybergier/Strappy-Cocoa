/* Unit-test the private wire adapter without adding a public/test-only API.
 * This TU replaces strappy_responses.c in this harness only. No network. */
#include "../strappy_responses.c"
#include <assert.h>

static void request_profile(void)
{
  const char *names[] = { "memory_read" };
  const char *forbidden[] = { "previous_response_id", "max_output_tokens",
    "temperature", "metadata", "prompt_cache_retention", "session_id" };
  strappy_config config;
  strappy_response_item_raw_record records[2];
  strappy_response_item_raw_record_list history;
  strappy_responses_owned_items new_items;
  char *items[2], *tools, *request, *error=NULL;
  cJSON *json, *input, *wire_tools, *space;
  size_t i;
  long first=0;
  strappy_config_init(&config);
  config.api_model=strappy_string_duplicate("fixture-model");
  config.web_provider=STRAPPY_WEB_PROVIDER_NATIVE;
  memset(records,0,sizeof(records));
  records[0].raw_json="{\"role\":\"system\",\"content\":\"Earlier instructions\"}";
  records[1].raw_json="{\"type\":\"function_call\",\"call_id\":\"c1\",\"name\":\"memory_read\",\"arguments\":\"{}\"}";
  history.records=records; history.count=2;
  items[0]="{\"type\":\"function_call_output\",\"call_id\":\"c1\",\"output\":\"empty\"}";
  items[1]="{\"role\":\"user\",\"content\":\"Fixture prompt\"}";
  new_items.items=items; new_items.count=2;
  tools=strappy_tools_responses_request_json_filtered_for_provider(
    "../../shared/Resources",names,1,STRAPPY_PROVIDER_KIND_OPENAI_OFFICIAL,
    STRAPPY_WEB_PROVIDER_NATIVE,&error);
  assert(tools && !error);
  request=strappy_responses_build_request_json(&config,
    STRAPPY_PROVIDER_KIND_OPENAI_OFFICIAL,"Fixture instructions",1,"group",0,
    tools,1,1,4096,&history,&new_items,&first,&error);
  assert(request && !error && first==2);
  json=cJSON_Parse(request); assert(json);
  assert(cJSON_IsTrue(cJSON_GetObjectItem(json,"stream")));
  assert(cJSON_IsFalse(cJSON_GetObjectItem(json,"store")));
  for (i=0;i<sizeof(forbidden)/sizeof(forbidden[0]);++i)
    assert(!cJSON_GetObjectItem(json,forbidden[i]));
  input=cJSON_GetObjectItem(json,"input");
  assert(cJSON_IsArray(input) && cJSON_GetArraySize(input)==4);
  assert(!strcmp(cJSON_GetObjectItem(cJSON_GetArrayItem(input,0),"role")->valuestring,"developer"));
  assert(!strcmp(cJSON_GetObjectItem(cJSON_GetArrayItem(input,1),"namespace")->valuestring,"strappy"));
  assert(!cJSON_GetObjectItem(cJSON_GetArrayItem(input,2),"namespace"));
  wire_tools=cJSON_GetObjectItem(json,"tools"); space=cJSON_GetArrayItem(wire_tools,0);
  assert(!strcmp(cJSON_GetObjectItem(space,"type")->valuestring,"namespace"));
  assert(!strcmp(cJSON_GetObjectItem(space,"name")->valuestring,"strappy"));
  assert(cJSON_GetArraySize(cJSON_GetObjectItem(space,"tools"))==1);
  assert(cJSON_IsFalse(cJSON_GetObjectItem(cJSON_GetArrayItem(
    cJSON_GetObjectItem(space,"tools"),0),"strict")));
  cJSON_Delete(json); free(request); free(tools);
  /* The legacy wire profile still uses its original flat function history. */
  request=strappy_responses_build_request_json(&config,
    STRAPPY_PROVIDER_KIND_OPENAI_CHATGPT,"Legacy instructions",1,"group",0,
    "[]",1,1,4096,&history,&new_items,&first,&error);
  assert(request && !strstr(request,"\"namespace\""));
  assert(strstr(request,"\"max_output_tokens\":4096"));
  free(request); strappy_config_destroy(&config);
}
static void error_case(const char *json, long status, int events,
                       int retry, int quota)
{
  strappy_responses_http_result http;
  strappy_responses_analysis analysis;
  char *error=NULL;
  strappy_responses_http_result_init(&http);
  http.http_status=status; http.response_event_received=events;
  assert(strappy_responses_analyze_json(json,&analysis,&error));
  assert(!error && !strappy_responses_http_is_success(&http,&analysis));
  assert(strappy_responses_should_retry(STRAPPY_PROVIDER_KIND_OPENAI_OFFICIAL,
    &http,&analysis)==retry);
  assert(strappy_responses_is_chatgpt_plan_limit(STRAPPY_PROVIDER_KIND_OPENAI_OFFICIAL,
    &http,&analysis)==quota);
  strappy_responses_analysis_destroy(&analysis);
  strappy_responses_http_result_destroy(&http);
}
int main(void)
{
  request_profile();
  error_case("{\"detail\":\"Policy denied\"}",403,0,0,0);
  error_case("{\"detail\":\"Routing unavailable\"}",503,0,1,0);
  error_case("{\"error\":{\"code\":\"subscription_sharing_usage_limit_exceeded\"}}",429,0,0,1);
  error_case("{\"error\":{\"code\":\"subscription_sharing_unsupported_capability\",\"param\":\"tools\"}}",400,0,0,0);
  error_case("{\"error\":{\"code\":\"subscription_sharing_user_not_eligible\"}}",403,0,0,0);
  error_case("{\"type\":\"error\",\"code\":\"subscription_sharing_usage_limit_exceeded\",\"message\":\"Limit\"}",200,1,0,1);
  error_case("{\"status\":\"failed\",\"error\":{\"code\":\"subscription_sharing_usage_unavailable\"}}",200,1,0,0);
  error_case("{\"status\":\"incomplete\",\"output\":[]}",200,1,0,0);
  puts("official_responses_harness: private request profile, full history, namespace replay, legacy isolation, admission/quota/incomplete/mid-stream failures passed");
  return 0;
}

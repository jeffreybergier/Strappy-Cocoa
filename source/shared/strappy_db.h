#ifndef STRAPPY_DB_H
#define STRAPPY_DB_H

#include "strappy_options.h"

#include <stddef.h>

#define STRAPPY_SESSION_DEFAULT_ROUND_LIMIT 50
#define STRAPPY_SESSION_MAX_LIMIT 2147483647

#ifdef __cplusplus
extern "C" {
#endif

/* Sidebar snapshots are independent read-only connections. Use on one thread,
 * close/reopen after writes, and never share a snapshot with the writer. */
#define STRAPPY_SIDEBAR_PAGE_SIZE 32U
typedef struct strappy_session_reader strappy_session_reader;
typedef struct strappy_sidebar_record {
  long long session_id;
  int has_new_answers;
  int prompt_in_flight; /* Latest committed run, captured with this snapshot. */
  long long last_activity_at_ms;
  char *name;
  char *model_name;
} strappy_sidebar_record;
typedef struct strappy_sidebar_page {
  strappy_sidebar_record records[STRAPPY_SIDEBAR_PAGE_SIZE];
  size_t count;
} strappy_sidebar_page;
int strappy_db_sidebar_open(const char *path, strappy_session_reader **out,
                            char **error_out);
void strappy_db_sidebar_close(strappy_session_reader *reader);
/* Identity-only projection in snapshot order; fails if capacity is too small. */
int strappy_db_sidebar_ids(strappy_session_reader *reader, long long *ids,
                           size_t capacity, char **error_out);
size_t strappy_db_sidebar_count(const strappy_session_reader *reader);
int strappy_db_sidebar_count_since(strappy_session_reader *reader, long long timestamp,
                                   size_t *count, char **error_out);
int strappy_db_sidebar_index(strappy_session_reader *reader, long long session_id,
                             size_t *index, char **error_out);
int strappy_db_sidebar_read(strappy_session_reader *reader, size_t offset,
                            strappy_sidebar_page *page, char **error_out);
void strappy_db_sidebar_page_destroy(strappy_sidebar_page *page);
/* Cumulative reader work, for regression tests and local profiling. */
unsigned long long strappy_db_sidebar_steps(const strappy_session_reader *reader);

typedef struct strappy_session_record {
  long long session_id;
  char *name;
  char *prompt;
  char *response;
  char *model;
  char *model_name;
  char *provider_account_id;
  char *assistant_set_id;
  char *created_at;
  char *last_activity_at;
  long long last_activity_at_ms;
  strappy_web_provider web_provider;
  int web_search_enabled;
  int bash_enabled;
  int limit_to_one_tool;
  int answer_quality_enabled;
  long round_limit;
  long http_status;
} strappy_session_record;

typedef struct strappy_session_record_list {
  strappy_session_record *records;
  size_t count;
} strappy_session_record_list;

typedef unsigned int strappy_session_option_mask;

enum {
  STRAPPY_SESSION_OPTION_MODEL = 1U << 0,
  STRAPPY_SESSION_OPTION_ASSISTANT_SET = 1U << 1,
  STRAPPY_SESSION_OPTION_WEB_PROVIDER = 1U << 2,
  STRAPPY_SESSION_OPTION_WEB_SEARCH = 1U << 3,
  STRAPPY_SESSION_OPTION_BASH = 1U << 4,
  STRAPPY_SESSION_OPTION_LIMIT_TO_ONE_TOOL = 1U << 5,
  STRAPPY_SESSION_OPTION_WORKING_DIRECTORY = 1U << 6,
  STRAPPY_SESSION_OPTION_PROVIDER_ACCOUNT = 1U << 7,
  STRAPPY_SESSION_OPTION_ROUND_LIMIT = 1U << 8,
  STRAPPY_SESSION_OPTION_ANSWER_QUALITY = 1U << 9,
  STRAPPY_SESSION_OPTION_ALL =
    STRAPPY_SESSION_OPTION_MODEL |
    STRAPPY_SESSION_OPTION_ASSISTANT_SET |
    STRAPPY_SESSION_OPTION_WEB_PROVIDER |
    STRAPPY_SESSION_OPTION_WEB_SEARCH |
    STRAPPY_SESSION_OPTION_BASH |
    STRAPPY_SESSION_OPTION_LIMIT_TO_ONE_TOOL |
    STRAPPY_SESSION_OPTION_WORKING_DIRECTORY |
    STRAPPY_SESSION_OPTION_PROVIDER_ACCOUNT |
    STRAPPY_SESSION_OPTION_ROUND_LIMIT |
    STRAPPY_SESSION_OPTION_ANSWER_QUALITY
};

typedef struct strappy_session_options {
  char *model_id;
  char *provider_account_id;
  char *assistant_set_id;
  char *working_directory;
  strappy_web_provider web_provider;
  int web_search_enabled;
  int bash_enabled;
  int limit_to_one_tool;
  int answer_quality_enabled;
  long round_limit;
} strappy_session_options;

typedef struct strappy_response_timeline_cursor {
  long long session_id;
  long long request_id;
  long long group_phase;
  long long attempt_index;
  long long attempt_phase;
  long long item_index;
  long long entry_type;
  long long row_id;
  int valid;
} strappy_response_timeline_cursor;

typedef struct strappy_session_message_record {
  long long message_id;
  long long session_id;
  long long turn_id;
  long long model_request_id;
  long long http_attempt_id;
  long prompt_index;
  long round_index;
  long attempt_index;
  double cumulative_usage_cost;
  int has_cumulative_usage_cost;
  long long cumulative_wait_ms;
  int has_cumulative_wait_ms;
  char *turn_key;
  char *prompt_group_key;
  char *actor;
  char *kind;
  char *api_role;
  char *render_role;
  char *role;
  char *content;
  char *model;
  char *metadata_json;
  char *render_state_json;
  char *message_json;
  char *reasoning;
  int reasoning_encrypted;
  char *message_key;
  char *target_message_key;
  char *direction;
  char *tool_call_id;
  char *tool_name;
  char *arguments_json;
  char *result_json;
  char *response_item_action_json;
  char *response_item_url;
  char *response_item_title;
  char *response_item_status;
  char *response_item_http_status;
  char *request_method;
  char *request_endpoint;
  char *created_at;
  char *attempt_state;
  int can_include_in_context;
  int include_in_context;
  int is_error;
  long http_status;
  strappy_response_timeline_cursor timeline_cursor;
} strappy_session_message_record;

typedef struct strappy_session_message_record_list {
  strappy_session_message_record *records;
  size_t count;
} strappy_session_message_record_list;

typedef struct strappy_response_call_begin_input {
  long long session_id;
  long long previous_call_id;
  const char *provider_account_id;
  const char *model_id;
  const char *prompt_group_key;
  const char *request_kind;
  long round_index;
  long attempt_index;
  long new_input_start_index;
  int input_from_current_turn;
  const char *request_method;
  const char *request_url;
  const char *request_headers_json;
  const char *request_json;
} strappy_response_call_begin_input;

typedef struct strappy_answer_quality_check_input {
  const char *check_key;
  const char *check_kind;
  const char *label;
  const char *status;
  const char *tool_name;
  const char *detail;
  long long evidence_item_id;
} strappy_answer_quality_check_input;

typedef struct strappy_answer_quality_audit_input {
  const char *outcome;
  const char *guidance_version;
  long long evaluated_at_ms;
  const strappy_answer_quality_check_input *checks;
  size_t check_count;
} strappy_answer_quality_audit_input;

typedef struct strappy_response_call_finish_input {
  long long call_id;
  const char *state;
  int is_error;
  int output_is_canonical;
  long http_status;
  long retry_after_seconds;
  long curl_code;
  long long started_at_ms;
  long long completed_at_ms;
  long long request_bytes;
  long long response_bytes;
  double name_lookup_seconds;
  double connect_seconds;
  double start_transfer_seconds;
  double total_seconds;
  const char *effective_url;
  const char *transport_error;
  const char *content_type;
  const char *request_id;
  const char *generation_id;
  const char *rate_limit_limit;
  const char *rate_limit_remaining;
  const char *rate_limit_reset;
  const char *rate_limit_limit_requests;
  const char *rate_limit_remaining_requests;
  const char *rate_limit_reset_requests;
  const char *rate_limit_limit_tokens;
  const char *rate_limit_remaining_tokens;
  const char *rate_limit_reset_tokens;
  const char *response_headers;
  const char *response_json;
  const strappy_answer_quality_audit_input *answer_quality_audit;
} strappy_response_call_finish_input;

typedef struct strappy_response_call_identity {
  long long session_id;
  long long session_created_at_ms;
  long long turn_id;
  long turn_ordinal;
  long long model_request_id;
  long round_index;
  long long http_attempt_id;
  long attempt_index;
} strappy_response_call_identity;

typedef struct strappy_response_item_raw_record {
  long long item_id;
  char *raw_json;
} strappy_response_item_raw_record;

typedef struct strappy_response_item_raw_record_list {
  strappy_response_item_raw_record *records;
  size_t count;
} strappy_response_item_raw_record_list;

typedef struct strappy_response_tool_execution_input {
  long long session_id;
  long long response_call_id;
  long output_index;
  const char *call_id;
  const char *tool_name;
  const char *arguments_json;
  const char *status;
  const char *output_json;
  const char *error_text;
  long long started_at_ms;
  long long completed_at_ms;
} strappy_response_tool_execution_input;

typedef struct strappy_discovered_database_input {
  const char *path;
  long long size;
  long long modified_at;
  unsigned long long device;
  unsigned long long inode;
  int is_valid_sqlite;
  const char *validation_error;
  const char *scan_root;
  const char *app_group_key;
  const char *app_name;
  const char *app_bundle_id;
  const char *app_container_path;
  const char *app_bundle_path;
  const char *app_source;
  const char *origin_kind;
  const char *location_tail;
  int hidden;
  const char *hidden_reason;
} strappy_discovered_database_input;

typedef struct strappy_discovered_database_record {
  long long catalog_id;
  char *assistant_database_id;
  char *path;
  long long size;
  long long modified_at;
  unsigned long long device;
  unsigned long long inode;
  int is_valid_sqlite;
  char *validation_error;
  char *scan_status;
  char *user_decision;
  char *scan_root;
  char *app_group_key;
  char *app_name;
  char *app_bundle_id;
  char *app_container_path;
  char *app_bundle_path;
  char *app_source;
  char *origin_kind;
  char *location_tail;
  int hidden;
  int auto_hidden;
  int has_hidden_override;
  int hidden_override;
  char *hidden_reason;
  char *first_seen_at;
  char *last_seen_at;
  char *last_scanned_at;
} strappy_discovered_database_record;

typedef struct strappy_discovered_database_record_list {
  strappy_discovered_database_record *records;
  size_t count;
} strappy_discovered_database_record_list;

typedef struct strappy_database_display_name_record {
  char *assistant_database_id;
  char *filename;
} strappy_database_display_name_record;

typedef struct strappy_database_display_name_record_list {
  strappy_database_display_name_record *records;
  size_t count;
} strappy_database_display_name_record_list;

typedef struct strappy_model_record {
  char *model_id;
  char *provider_account_id;
  char *provider_id;
  char *provider_account_name;
  char *wire_model_id;
  char *billing_kind;
  int reasoning_enabled;
  int local_functions_enabled;
  int image_input_enabled;
  int hosted_tools_enabled;
  char *canonical_slug;
  char *hugging_face_id;
  char *name;
  char *description;
  long long context_length;
  long long created;
  char *architecture_modality;
  char *architecture_tokenizer;
  char *architecture_instruct_type;
  char *pricing_prompt;
  char *pricing_completion;
  char *pricing_request;
  char *pricing_image;
  char *pricing_audio;
  char *pricing_web_search;
  char *pricing_internal_reasoning;
  char *pricing_input_cache_read;
  char *pricing_input_cache_write;
  long long top_provider_context_length;
  long long top_provider_max_completion_tokens;
  int top_provider_is_moderated;
  char *knowledge_cutoff;
  char *expiration_date;
  char *links_details;
  char *links_json;
  char *reasoning_json;
  char *benchmarks_json;
  char *default_parameters_json;
  char *per_request_limits_json;
  char *raw_json;
  char *fetched_at;
  int selected;
  int allowed;
} strappy_model_record;

typedef struct strappy_model_record_list {
  strappy_model_record *records;
  size_t count;
} strappy_model_record_list;

typedef struct strappy_catalog_sort {
  const char *key;
  int ascending;
} strappy_catalog_sort;

/* Preference-list snapshots: one active model per provider/wire identity,
 * restricted to providers with an active account. TEMP search/order keys are
 * reused by queries. Main-database writes require a new snapshot. */
typedef struct strappy_model_reader strappy_model_reader;
typedef struct strappy_model_list_text {
  int (*contains)(const char *text, const char *needle);
  char *(*search_text)(size_t count, const char *const *values);
  int (*compare)(const char *left, const char *right);
} strappy_model_list_text;
int strappy_db_model_list_open(const char *path, const char *custom_provider_name,
  const char *search, const strappy_catalog_sort *sort, size_t sort_count,
  const strappy_model_list_text *text, strappy_model_reader **out, char **error_out);
void strappy_db_model_list_close(strappy_model_reader *reader);
size_t strappy_db_model_list_count(const strappy_model_reader *reader);
size_t strappy_db_model_list_total_count(const strappy_model_reader *reader);
size_t strappy_db_model_list_allowed_count(const strappy_model_reader *reader);
int strappy_db_model_list_has_accounts(const strappy_model_reader *reader);
int strappy_db_model_list_query(strappy_model_reader *reader, const char *search,
  const strappy_catalog_sort *sort, size_t sort_count, char **error_out);
int strappy_db_model_list_page(strappy_model_reader *reader, size_t offset,
  strappy_model_record_list *list, char **error_out);
int strappy_db_model_list_index(strappy_model_reader *reader, const char *model_id,
  size_t *index, char **error_out);
typedef void (*strappy_model_list_group_callback)(void *context, const char *provider,
  const char *title, size_t offset, size_t count);
/* Requires provider as the leading sort key. */
int strappy_db_model_list_groups(strappy_model_reader *reader,
  strappy_model_list_group_callback callback, void *context, char **error_out);
/* Reads only identity metadata, at most limit rows, without fetching payloads. */
typedef void (*strappy_model_list_id_callback)(void *context, const char *identifier);
int strappy_db_model_list_ids(strappy_model_reader *reader, size_t limit,
  strappy_model_list_id_callback callback, void *context, char **error_out);
unsigned long long strappy_db_model_list_page_steps(const strappy_model_reader *reader);

/* Source compatibility while Cocoa call sites move to the generic names. */
typedef strappy_model_record strappy_openrouter_model_record;
typedef strappy_model_record_list strappy_openrouter_model_record_list;

typedef struct strappy_model_route_record {
  char *model_id;
  char *provider_account_id;
  char *provider_id;
  char *responses_endpoint;
  char *wire_model_id;
  char *billing_kind;
  long long max_output_tokens;
  int reasoning_enabled;
  int local_functions_enabled;
  int hosted_tools_enabled;
} strappy_model_route_record;

#define STRAPPY_PROVIDER_ACCOUNT_ACTIVE "active"
#define STRAPPY_PROVIDER_ACCOUNT_ARCHIVED "archived"

typedef struct strappy_provider_account_record {
  char *account_id;
  char *provider_id;
  char *display_name;
  char *lifecycle_state;
  char *responses_endpoint;
  long long max_output_tokens;
  long long created_at_ms;
  long long updated_at_ms;
  long long last_used_at_ms;
  int has_last_used_at_ms;
} strappy_provider_account_record;

typedef struct strappy_provider_account_record_list {
  strappy_provider_account_record *records;
  size_t count;
} strappy_provider_account_record_list;

typedef struct strappy_manual_model_input {
  const char *wire_model_id;
  const char *display_name;
  long long context_window_tokens;
  long long max_output_tokens;
  int reasoning_enabled;
  int local_functions_enabled;
  int image_input_enabled;
  const char *pricing_prompt;
  const char *pricing_completion;
  const char *pricing_input_cache_read;
  const char *pricing_input_cache_write;
} strappy_manual_model_input;

void strappy_session_record_init(strappy_session_record *record);
void strappy_session_record_destroy(strappy_session_record *record);
void strappy_session_record_list_init(strappy_session_record_list *list);
void strappy_session_record_list_destroy(strappy_session_record_list *list);
void strappy_session_options_init(strappy_session_options *options);
void strappy_session_options_destroy(strappy_session_options *options);
void strappy_response_timeline_cursor_init(
  strappy_response_timeline_cursor *cursor);
void strappy_session_message_record_init(strappy_session_message_record *record);
void strappy_session_message_record_destroy(strappy_session_message_record *record);
void strappy_session_message_record_list_init(strappy_session_message_record_list *list);
void strappy_session_message_record_list_destroy(strappy_session_message_record_list *list);
void strappy_response_item_raw_record_list_init(
  strappy_response_item_raw_record_list *list);
void strappy_response_item_raw_record_list_destroy(
  strappy_response_item_raw_record_list *list);
void strappy_discovered_database_record_init(strappy_discovered_database_record *record);
void strappy_discovered_database_record_destroy(strappy_discovered_database_record *record);
void strappy_discovered_database_record_list_init(strappy_discovered_database_record_list *list);
void strappy_discovered_database_record_list_destroy(strappy_discovered_database_record_list *list);
void strappy_database_display_name_record_list_init(
  strappy_database_display_name_record_list *list);
void strappy_database_display_name_record_list_destroy(
  strappy_database_display_name_record_list *list);
void strappy_model_record_init(strappy_model_record *record);
void strappy_model_record_destroy(strappy_model_record *record);
void strappy_model_record_list_init(strappy_model_record_list *list);
void strappy_model_record_list_destroy(strappy_model_record_list *list);
void strappy_model_route_record_init(strappy_model_route_record *record);
void strappy_model_route_record_destroy(strappy_model_route_record *record);
void strappy_provider_account_record_init(
  strappy_provider_account_record *record);
void strappy_provider_account_record_destroy(
  strappy_provider_account_record *record);
void strappy_provider_account_record_list_init(
  strappy_provider_account_record_list *list);
void strappy_provider_account_record_list_destroy(
  strappy_provider_account_record_list *list);
void strappy_openrouter_model_record_init(strappy_openrouter_model_record *record);
void strappy_openrouter_model_record_destroy(strappy_openrouter_model_record *record);
void strappy_openrouter_model_record_list_init(strappy_openrouter_model_record_list *list);
void strappy_openrouter_model_record_list_destroy(strappy_openrouter_model_record_list *list);

/* Writer capability is compiled only into daemon and offline test targets. */
int strappy_db_writer_available(char **error_out);
/* Validate an existing store without creating or repairing anything. */
/* Service monitor only: readiness never grants write capability. */
void strappy_db_set_service_ready(const char *path, int ready);
/* Thread-safe handshake state only; does not open/validate the database. */
int strappy_db_service_ready(const char *path);
int strappy_db_check_reader(const char *db_path, char **error_out);
/* After all workers join: passive checkpoint and close the writer. Readers
 * never call this. SQLite automatic checkpoints remain enabled while running. */
void strappy_db_shutdown_connection(void);

int strappy_db_initialize(const char *db_path, char **error_out);
int strappy_db_create_provider_account(const char *db_path,
                                       const char *provider_id,
                                       const char *display_name,
                                       const char *responses_endpoint,
                                       char **account_id_out,
                                       char **error_out);
int strappy_db_restore_provider_account(const char *db_path,
                                        const char *account_id,
                                        const char *provider_id,
                                        const char *display_name,
                                        const char *responses_endpoint,
                                        char **error_out);
int strappy_db_list_provider_accounts(
  const char *db_path,
  const char *provider_id,
  int include_archived,
  strappy_provider_account_record_list *list,
  char **error_out);
int strappy_db_get_provider_account(const char *db_path,
                                    const char *account_id,
                                    strappy_provider_account_record *record,
                                    char **error_out);
int strappy_db_update_provider_account(const char *db_path,
                                       const char *account_id,
                                       const char *display_name,
                                       const char *responses_endpoint,
                                       long long max_output_tokens,
                                       char **error_out);
int strappy_db_archive_provider_account(const char *db_path,
                                        const char *account_id,
                                        char **error_out);
int strappy_db_mark_provider_account_used(const char *db_path,
                                          const char *account_id,
                                          long long used_at_ms,
                                          char **error_out);
int strappy_db_get_designated_provider_account(const char *db_path,
                                               const char *provider_id,
                                               char **account_id_out,
                                               char **error_out);
int strappy_db_save_discovered_databases(
  const char *db_path,
  const strappy_discovered_database_input *records,
  size_t count,
  char **error_out);
int strappy_db_save_discovered_databases_for_scan_run(
  const char *db_path,
  const strappy_discovered_database_input *records,
  size_t count,
  long long scan_run_id,
  char **error_out);
int strappy_db_begin_discovered_database_scan(
  const char *db_path,
  const char *scan_root,
  long long *scan_run_id_out,
  char **error_out);
/* Starts a scan run without deactivating locations unseen by this run. */
int strappy_db_begin_incremental_discovered_database_scan(
  const char *db_path,
  const char *scan_root,
  long long *scan_run_id_out,
  char **error_out);
int strappy_db_finish_discovered_database_scan(
  const char *db_path,
  long long scan_run_id,
  const char *state,
  const char *error_message,
  char **error_out);
/* On successful completion, deactivates locations unseen by this scan run.
 * The caller must have considered every previously active path for the root. */
int strappy_db_finish_incremental_discovered_database_scan(
  const char *db_path,
  long long scan_run_id,
  const char *state,
  const char *error_message,
  char **error_out);
int strappy_db_replace_discovered_databases_for_scan_root(
  const char *db_path,
  const strappy_discovered_database_input *records,
  size_t count,
  const char *scan_root,
  char **error_out);
/* Catalog snapshots keep an indexed temporary ordering, not hydrated records.
 * Callbacks provide the host's Unicode/path semantics; returned text is malloc'd.
 * A reader and its callbacks are confined to the opening thread. */
typedef struct strappy_catalog_reader strappy_catalog_reader;
typedef struct strappy_catalog_text {
  char *(*field)(const char *kind, const char *path, const char *name,
                 const char *group);
  int (*compare)(const char *left, const char *right);
  int (*contains)(const char *text, const char *needle);
} strappy_catalog_text;
int strappy_db_catalog_open(const char *path, const char *search, int show_hidden,
  const strappy_catalog_sort *sort, size_t sort_count,
  const strappy_catalog_text *text, strappy_catalog_reader **out, char **error_out);
int strappy_db_catalog_query(strappy_catalog_reader *reader, const char *search,
  int show_hidden, const strappy_catalog_sort *sort, size_t sort_count, char **error_out);
void strappy_db_catalog_close(strappy_catalog_reader *reader);
/* Bounded catalog identity projection; does not read database row payloads. */
int strappy_db_catalog_ids(strappy_catalog_reader *reader, long long *ids,
                          size_t capacity, char **error_out);
size_t strappy_db_catalog_count(const strappy_catalog_reader *reader);
size_t strappy_db_catalog_total_count(const strappy_catalog_reader *reader);
size_t strappy_db_catalog_allowed_count(const strappy_catalog_reader *reader);
size_t strappy_db_catalog_hidden_count(const strappy_catalog_reader *reader);
unsigned long long strappy_db_catalog_page_steps(const strappy_catalog_reader *reader);
int strappy_db_catalog_page(strappy_catalog_reader *reader, size_t offset,
  strappy_discovered_database_record_list *list, char **error_out);
int strappy_db_catalog_index(strappy_catalog_reader *reader, long long catalog_id,
  size_t *index, char **error_out);
typedef void (*strappy_catalog_group_callback)(void *context, const char *name,
  const char *group, const char *bundle, size_t offset, size_t count,
  int disambiguate);
int strappy_db_catalog_groups(strappy_catalog_reader *reader,
  strappy_catalog_group_callback callback, void *context, char **error_out);

int strappy_db_list_discovered_databases(
  const char *db_path,
  strappy_discovered_database_record_list *list,
  char **error_out);
int strappy_db_list_approved_database_display_names(
  const char *db_path,
  strappy_database_display_name_record_list *list,
  char **error_out);
int strappy_db_update_discovered_database_decision(
  const char *db_path,
  long long catalog_id,
  const char *user_decision,
  char **error_out);
int strappy_db_update_discovered_database_hidden(const char *db_path,
                                                 long long catalog_id,
                                                 int hidden,
                                                 char **error_out);
int strappy_db_create_session(const char *db_path,
                              long long *session_id_out,
                              char **error_out);
/* Stable local validation diagnostic; safe to classify at the IPC boundary. */
#define STRAPPY_DB_ACCOUNT_REQUIRED_ERROR \
  "Add an account before creating a session."
int strappy_db_create_session_with_working_directory(
  const char *db_path,
  const char *working_directory,
  long long *session_id_out,
  char **error_out);
int strappy_db_load_session_options(
  const char *db_path,
  long long session_id,
  strappy_session_options *options,
  char **error_out);
int strappy_db_load_default_session_options(
  const char *db_path,
  const char *fallback_working_directory,
  strappy_session_options *options,
  char **error_out);
int strappy_db_update_session_options(
  const char *db_path,
  long long session_id,
  const strappy_session_options *options,
  strappy_session_option_mask changed_fields,
  strappy_session_options *saved_options_out,
  strappy_session_option_mask *actual_changed_fields_out,
  char **error_out);
int strappy_db_update_default_session_options(
  const char *db_path,
  const char *fallback_working_directory,
  const strappy_session_options *options,
  strappy_session_option_mask changed_fields,
  strappy_session_options *saved_options_out,
  strappy_session_option_mask *actual_changed_fields_out,
  char **error_out);
/*
 * Narrow accessors remain for tool boundaries and compatibility. New callers
 * that edit session settings should use strappy_db_update_session_options();
 * these single-field setters delegate to that masked transaction.
 */
int strappy_db_get_session_working_directory(
  const char *db_path,
  long long session_id,
  char **working_directory_out,
  char **error_out);
int strappy_db_update_session_working_directory(
  const char *db_path,
  long long session_id,
  const char *working_directory,
  char **error_out);
int strappy_db_update_session_name(const char *db_path,
                                   long long session_id,
                                   const char *name,
                                   char **error_out);
int strappy_db_update_session_web_provider(
  const char *db_path,
  long long session_id,
  strappy_web_provider web_provider,
  char **error_out);
int strappy_db_update_session_web_search_enabled(
  const char *db_path,
  long long session_id,
  int web_search_enabled,
  char **error_out);
int strappy_db_get_session_bash_enabled(const char *db_path,
                                        long long session_id,
                                        int *bash_enabled_out,
                                        char **error_out);
int strappy_db_update_session_bash_enabled(const char *db_path,
                                           long long session_id,
                                           int bash_enabled,
                                           char **error_out);
int strappy_db_update_session_limit_to_one_tool(const char *db_path,
                                                long long session_id,
                                                int limit_to_one_tool,
                                                char **error_out);
int strappy_db_get_session_assistant_set(const char *db_path,
                                         long long session_id,
                                         char **assistant_set_id_out,
                                         char **error_out);
int strappy_db_update_session_assistant_set(const char *db_path,
                                            long long session_id,
                                            const char *assistant_set_id,
                                            char **error_out);
int strappy_db_list_sessions(const char *db_path,
                             strappy_session_record_list *list,
                             char **error_out);
int strappy_db_load_session(const char *db_path,
                            long long session_id,
                            strappy_session_record *record,
                            char **error_out);
int strappy_db_load_session_list_record(const char *db_path,
                                        long long session_id,
                                        strappy_session_record *record,
                                        char **error_out);
int strappy_db_delete_session(const char *db_path,
                              long long session_id,
                              char **error_out);
int strappy_db_load_session_message_by_key(
  const char *db_path,
  long long session_id,
  const char *message_key,
  strappy_session_message_record *record,
  char **error_out);
int strappy_db_begin_response_call(
  const char *db_path,
  const strappy_response_call_begin_input *input,
  long long *call_id_out,
  char **error_out);
int strappy_db_get_response_call_identity(
  const char *db_path,
  long long call_id,
  strappy_response_call_identity *identity_out,
  char **error_out);
int strappy_db_finish_response_call(
  const char *db_path,
  const strappy_response_call_finish_input *input,
  char **error_out);
int strappy_db_set_response_round_wall_duration(
  const char *db_path,
  long long response_call_id,
  long long wall_duration_ms,
  char **error_out);
int strappy_db_mark_response_call_round_limit(
  const char *db_path,
  long long call_id,
  const char *message,
  char **error_out);
int strappy_db_list_canonical_response_items(
  const char *db_path,
  long long session_id,
  strappy_response_item_raw_record_list *list,
  char **error_out);
int strappy_db_save_response_tool_execution(
  const char *db_path,
  const strappy_response_tool_execution_input *input,
  char **error_out);
int strappy_db_finalize_cancelled_response_tool_outputs(
  const char *db_path,
  long long session_id,
  long long response_call_id,
  const char * const *item_jsons,
  size_t item_count,
  char **error_out);
int strappy_db_update_response_session_summary(
  const char *db_path,
  long long session_id,
  const char *prompt,
  const char *response,
  const char *model,
  long http_status,
  char **error_out);
int strappy_db_list_response_timeline(
  const char *db_path,
  long long session_id,
  strappy_session_message_record_list *list,
  char **error_out);
int strappy_db_list_response_timeline_from_request(
  const char *db_path, long long session_id, long long minimum_request,
  strappy_session_message_record_list *list, char **error_out);

int strappy_db_list_response_timeline_after(
  const char *db_path,
  long long session_id,
  const strappy_response_timeline_cursor *after_cursor,
  strappy_session_message_record_list *list,
  strappy_response_timeline_cursor *next_cursor_out,
  char **error_out);
int strappy_db_load_response_timeline_cursor(
  const char *db_path,
  long long session_id,
  strappy_response_timeline_cursor *cursor_out,
  char **error_out);
int strappy_db_update_model_request_include_in_context(
  const char *db_path,
  long long session_id,
  long long model_request_id,
  int include_in_context,
  char **error_out);
int strappy_db_exclude_prompt_group_from_context(
  const char *db_path,
  long long session_id,
  const char *prompt_group_key,
  char **error_out);
int strappy_db_save_openrouter_models_json(const char *db_path,
                                           const char *json,
                                           char **error_out);
/* Official model catalog is account-specific. Import atomically preserves
 * history/model IDs and replaces only this account's availability/order. */
int strappy_db_save_official_models_json(const char *db_path,
  const char *account_id, const char *json, char **error_out);
int strappy_db_save_account_models_json(const char *db_path,
                                        const char *provider_account_id,
                                        const char *json,
                                        char **error_out);
int strappy_db_import_bundled_models_json(const char *db_path,
                                          const char *json,
                                          char **error_out);
int strappy_db_import_bundled_models_json_for_account(
  const char *db_path,
  const char *provider_account_id,
  const char *json,
  char **error_out);
int strappy_db_create_manual_model(const char *db_path,
                                   const char *provider_id,
                                   const strappy_manual_model_input *input,
                                   char **model_id_out,
                                   char **error_out);
int strappy_db_update_manual_model(const char *db_path,
                                   const char *provider_id,
                                   const strappy_manual_model_input *input,
                                   char **error_out);
int strappy_db_archive_manual_model(const char *db_path,
                                    const char *provider_id,
                                    const char *wire_model_id,
                                    char **error_out);
int strappy_db_list_models_matching(
  const char *db_path,
  const char *search_text,
  strappy_model_record_list *list,
  char **error_out);
int strappy_db_list_models_for_configured_providers(
  const char *db_path,
  strappy_model_record_list *list,
  char **error_out);
int strappy_db_list_models_for_account(
  const char *db_path,
  const char *provider_account_id,
  const char *search_text,
  int allowed_only,
  strappy_model_record_list *list,
  char **error_out);
int strappy_db_get_account_model_id(const char *db_path,
                                    const char *provider_account_id,
                                    const char *wire_model_id,
                                    char **model_id_out,
                                    char **error_out);
int strappy_db_list_models(const char *db_path,
                           strappy_model_record_list *list,
                           char **error_out);
int strappy_db_list_allowed_models(const char *db_path,
                                   strappy_model_record_list *list,
                                   char **error_out);
int strappy_db_set_model_allowed(const char *db_path,
                                 const char *model_id,
                                 int allowed,
                                 char **error_out);
int strappy_db_set_default_model(const char *db_path,
                                 const char *model_id,
                                 char **error_out);
int strappy_db_get_default_model(const char *db_path,
                                 char **model_id_out,
                                 char **error_out);
int strappy_db_set_default_account_model(const char *db_path,
                                         const char *provider_account_id,
                                         const char *model_id,
                                         char **error_out);
int strappy_db_get_default_account_model(const char *db_path,
                                         char **provider_account_id_out,
                                         char **model_id_out,
                                         char **error_out);
int strappy_db_list_openrouter_models_matching(
  const char *db_path,
  const char *search_text,
  strappy_openrouter_model_record_list *list,
  char **error_out);
int strappy_db_list_openrouter_models(
  const char *db_path,
  strappy_openrouter_model_record_list *list,
  char **error_out);
int strappy_db_list_allowed_openrouter_models(
  const char *db_path,
  strappy_openrouter_model_record_list *list,
  char **error_out);
int strappy_db_set_openrouter_model_allowed(const char *db_path,
                                            const char *model_id,
                                            int allowed,
                                            char **error_out);
int strappy_db_set_default_openrouter_model(const char *db_path,
                                            const char *model_id,
                                            char **error_out);
int strappy_db_get_default_openrouter_model(const char *db_path,
                                            char **model_id_out,
                                            char **error_out);
int strappy_db_update_session_model(const char *db_path,
                                    long long session_id,
                                    const char *model_id,
                                    char **error_out);
int strappy_db_get_session_model(const char *db_path,
                                 long long session_id,
                                 char **model_id_out,
                                 char **error_out);
int strappy_db_get_session_model_route(
  const char *db_path,
  long long session_id,
  strappy_model_route_record *route,
  char **error_out);

#ifdef __cplusplus
}
#endif

#endif

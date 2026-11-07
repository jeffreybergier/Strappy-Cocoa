STRAPPY_SOURCE_ROOT := ../..
include ../store.mk
STRAPPY_IPC_SOURCES = ../../shared/strappy_ipc.c ../../shared/XPFoundation/strappy_ipc_platform.c ../strappy_ipc_server.c
# Linux-only shared-core harnesses.
#
# These are developer smoke tests for Strappy's portable C code. They compile
# the shared sources directly against the host sqlite3 library and the cJSON
# source vendored in the Altivec tree.

CC := clang
NODE ?= node
ALTIVEC_ROOT ?= /altivec
CJSON_DIR ?= $(ALTIVEC_ROOT)/libs/core/third_party/cJSON
FONTAWESOME_FONT_DIR ?= $(ALTIVEC_ROOT)/libs/cocoa/build-phone/Resources/Fonts
SHARED_DIR := ../../shared
STRAPPY_INFO_PLIST_PATH ?= $(abspath ../../macOS/Info.plist)
PROJECT_ROOT := $(abspath $(dir $(firstword $(MAKEFILE_LIST)))/../../..)
BUILD_ROOT ?= $(PROJECT_ROOT)/build
override BUILD_ROOT := $(abspath $(if $(filter /%,$(BUILD_ROOT)),$(BUILD_ROOT),$(PROJECT_ROOT)/$(BUILD_ROOT)))
BUILD_DIR := $(BUILD_ROOT)/tests/linux/daemon
export BUILD_ROOT
export STRAPPY_TEST_BUILD_DIR := $(BUILD_DIR)
TEST_DIR := $(BUILD_DIR)/fixtures
export STRAPPY_TEST_RESOURCE_DIR := $(TEST_DIR)/daemon-resources
export STRAPPY_INFO_PLIST_PATH
STRAPPY_DB_SOURCES = \
	$(SHARED_DIR)/strappy_options.c \
	$(SHARED_DIR)/strappy_provider.c \
	$(SHARED_DIR)/strappy_db.c \
	$(SHARED_DIR)/strappy_db_catalog.c \
	$(SHARED_DIR)/strappy_db_sidebar.c \
	$(SHARED_DIR)/strappy_db_sessions.c \
	$(SHARED_DIR)/strappy_db_responses.c
STRAPPY_PLATFORM_SOURCES = \
	$(SHARED_DIR)/strappy_cocoa.c \
	$(SHARED_DIR)/strappy_calendar.c
FONTAWESOME_GENERATOR := $(SHARED_DIR)/tools/generate_fontawesome_webview_map.py
FONTAWESOME_ICONS_RESOURCE := $(SHARED_DIR)/Resources/FontAwesomeIcons.json
FONTAWESOME_WEBVIEW_MAP := $(BUILD_DIR)/generated/strappy_fontawesome_icons.inc
CPPFLAGS += -DSTRAPPY_FONTAWESOME_MAP=\"$(FONTAWESOME_WEBVIEW_MAP)\"
FONTAWESOME_GENERATED := $(FONTAWESOME_WEBVIEW_MAP)
FONTAWESOME_FONT_FILES := \
	$(FONTAWESOME_FONT_DIR)/FA7-Solid-900.otf \
	$(FONTAWESOME_FONT_DIR)/FA7-Regular-400.otf \
	$(FONTAWESOME_FONT_DIR)/FA7-Brands-400.otf

CPPFLAGS += -I$(ALTIVEC_ROOT)/libs/cocoa-sqlite
CPPFLAGS += -DSTRAPPY_DB_WRITER=1 -I$(SHARED_DIR) -I.. -I$(CJSON_DIR)
CFLAGS ?= -std=c99 -Wall -Wextra -Wconversion -Wsign-conversion -Wfloat-conversion
SQLITE_LIBS ?= -lsqlite3
THREAD_LIBS ?= -pthread
DATABASE_QUERY_HARNESS := $(BUILD_DIR)/database_query_harness
BASH_HARNESS := $(BUILD_DIR)/bash_harness
WEBVIEW_HARNESS := $(BUILD_DIR)/webview_harness
WEBVIEW_PAGE_FIXTURE := $(BUILD_DIR)/webview-page.html
RESPONSES_HARNESS := $(BUILD_DIR)/responses_harness
PROMPT_GENERATOR_HARNESS := $(BUILD_DIR)/prompt_generator_harness
SCANNER_PROFILE_HARNESS := $(BUILD_DIR)/scanner_profile_harness
OPENAI_OAUTH_POC := $(BUILD_DIR)/openai_oauth_poc
OPENAI_OAUTH_HARNESS := $(BUILD_DIR)/openai_oauth_harness
CHATGPT_ADAPTER_HARNESS := $(BUILD_DIR)/chatgpt_adapter_harness
CHATGPT_COMPATIBILITY_PROBE := $(BUILD_DIR)/chatgpt_compatibility_probe
OTHER_OPENROUTER_COMPATIBILITY_PROBE := \
	$(BUILD_DIR)/other_openrouter_compatibility_probe
PROVIDER_REGISTRY_HARNESS := $(BUILD_DIR)/provider_registry_harness
CALENDAR_HARNESS := $(BUILD_DIR)/calendar_harness
STRAPPY_CHATGPT_PROBE_CREDENTIAL_PATH ?= \
	$(abspath ../../../.env.chatgpt.json)
STRAPPY_OTHER_PROBE_ENV_PATH ?= $(abspath ../../../.env)
PROMPT_OUTPUT_DIR ?= $(BUILD_DIR)/system-prompts

ifeq ($(strip $(TMPDIR)),)
TMPDIR := $(abspath $(TEST_DIR))
endif
export TMPDIR

DATABASE_QUERY_HARNESS_SOURCES = \
	database_query_harness.c \
	$(STRAPPY_PLATFORM_SOURCES) \
	../strappy_client.c \
	../strappy_sse.c \
	../strappy_identity.c \
	../strappy_config.c \
	../strappy_model_catalog.c \
	../strappy_bundled_catalog.c \
	../strappy_tools.c \
	$(SHARED_DIR)/strappy_tool_metadata.c \
	../strappy_skills.c \
	$(SHARED_DIR)/strappy_study.c \
	../strappy_study_execution.c \
	../strappy_bash.c \
	../strappy_file_read.c \
	../strappy_file_mutation.c \
	../strappy_file_write.c \
	../strappy_file_edit.c \
	$(STRAPPY_DB_SOURCES) \
	../strappy_file_scanner.c \
	$(SHARED_DIR)/strappy_core.c \
	$(SHARED_DIR)/strappy_assistant_sets.c \
	$(CJSON_DIR)/cJSON.c

BASH_HARNESS_SOURCES = \
	bash_harness.c \
	../strappy_bash.c \
	$(STRAPPY_PLATFORM_SOURCES) \
	../strappy_config.c \
	$(STRAPPY_DB_SOURCES) \
	$(SHARED_DIR)/strappy_core.c \
	$(SHARED_DIR)/strappy_assistant_sets.c \
	$(CJSON_DIR)/cJSON.c

WEBVIEW_HARNESS_SOURCES = \
	webview_harness.c \
	$(SHARED_DIR)/strappy_webview.c \
	$(STRAPPY_PLATFORM_SOURCES) \
	$(SHARED_DIR)/strappy_core.c \
	$(CJSON_DIR)/cJSON.c

RESPONSES_HARNESS_SOURCES = \
	responses_harness.c \
	../strappy_client.c \
	../strappy_sse.c \
	../strappy_identity.c \
	../strappy_config.c \
	$(STRAPPY_PLATFORM_SOURCES) \
	$(SHARED_DIR)/strappy_core.c \
	$(STRAPPY_DB_SOURCES) \
	../strappy_model_catalog.c \
	../strappy_bundled_catalog.c \
	$(SHARED_DIR)/strappy_prompt.c \
	$(SHARED_DIR)/strappy_quality_policy.c \
	$(SHARED_DIR)/strappy_assistant_sets.c \
	../strappy_debug_capture.c \
	../strappy_responses.c \
	$(SHARED_DIR)/strappy_session.c \
	../strappy_session_execution.c \
	../strappy_tools.c \
	$(SHARED_DIR)/strappy_tool_metadata.c \
	../strappy_skills.c \
	$(SHARED_DIR)/strappy_study.c \
	../strappy_study_execution.c \
	../strappy_bash.c \
	../strappy_file_read.c \
	../strappy_file_mutation.c \
	../strappy_file_write.c \
	../strappy_file_edit.c \
	$(SHARED_DIR)/strappy_webview.c \
	$(CJSON_DIR)/cJSON.c

PROMPT_GENERATOR_HARNESS_SOURCES = \
	prompt_generator_harness.c \
	$(SHARED_DIR)/strappy_prompt.c \
	$(SHARED_DIR)/strappy_quality_policy.c \
	../strappy_tools.c \
	$(SHARED_DIR)/strappy_tool_metadata.c \
	../strappy_skills.c \
	$(SHARED_DIR)/strappy_study.c \
	../strappy_study_execution.c \
	../strappy_client.c \
	../strappy_sse.c \
	../strappy_identity.c \
	../strappy_config.c \
	../strappy_bash.c \
	../strappy_file_read.c \
	../strappy_file_mutation.c \
	../strappy_file_write.c \
	../strappy_file_edit.c \
	$(SHARED_DIR)/strappy_assistant_sets.c \
	$(STRAPPY_PLATFORM_SOURCES) \
	$(SHARED_DIR)/strappy_core.c \
	$(STRAPPY_DB_SOURCES) \
	$(CJSON_DIR)/cJSON.c

SCANNER_PROFILE_HARNESS_SOURCES = \
	scanner_profile_harness.c \
	../strappy_file_scanner.c \
	$(STRAPPY_PLATFORM_SOURCES) \
	$(SHARED_DIR)/strappy_core.c

OPENAI_OAUTH_POC_SOURCES = \
	openai_oauth_poc.c \
	../strappy_identity.c \
	$(STRAPPY_PLATFORM_SOURCES) \
	$(SHARED_DIR)/strappy_core.c \
	$(CJSON_DIR)/cJSON.c

OPENAI_OAUTH_HARNESS_SOURCES = \
	openai_oauth_harness.c \
	../strappy_openai_oauth.c \
	../strappy_identity.c \
	$(STRAPPY_PLATFORM_SOURCES) \
	$(SHARED_DIR)/strappy_core.c \
	$(CJSON_DIR)/cJSON.c

CHATGPT_ADAPTER_HARNESS_SOURCES = \
	chatgpt_adapter_harness.c \
	../strappy_client.c \
	../strappy_sse.c \
	../strappy_identity.c \
	../strappy_config.c \
	$(SHARED_DIR)/strappy_options.c \
	$(SHARED_DIR)/strappy_provider.c \
	$(STRAPPY_PLATFORM_SOURCES) \
	$(SHARED_DIR)/strappy_core.c \
	$(CJSON_DIR)/cJSON.c

CHATGPT_COMPATIBILITY_PROBE_SOURCES = \
	chatgpt_compatibility_probe.c \
	../strappy_client.c \
	../strappy_sse.c \
	../strappy_openai_oauth.c \
	../strappy_identity.c \
	../strappy_config.c \
	$(SHARED_DIR)/strappy_options.c \
	$(SHARED_DIR)/strappy_provider.c \
	$(STRAPPY_PLATFORM_SOURCES) \
	$(SHARED_DIR)/strappy_core.c \
	$(CJSON_DIR)/cJSON.c

OTHER_OPENROUTER_COMPATIBILITY_PROBE_SOURCES = \
	other_openrouter_compatibility_probe.c \
	../strappy_client.c \
	../strappy_sse.c \
	../strappy_identity.c \
	../strappy_config.c \
	$(SHARED_DIR)/strappy_options.c \
	$(SHARED_DIR)/strappy_provider.c \
	$(STRAPPY_PLATFORM_SOURCES) \
	$(SHARED_DIR)/strappy_core.c \
	$(CJSON_DIR)/cJSON.c

PROVIDER_REGISTRY_HARNESS_SOURCES = \
	provider_registry_harness.c \
	$(SHARED_DIR)/strappy_options.c \
	$(SHARED_DIR)/strappy_provider.c \
	$(SHARED_DIR)/strappy_core.c

CALENDAR_HARNESS_SOURCES = \
	calendar_harness.c \
	$(SHARED_DIR)/strappy_calendar.c \
	$(SHARED_DIR)/strappy_core.c

ifeq ($(shell uname -s),Darwin)
CPPFLAGS += -D_DARWIN_C_SOURCE
PLATFORM_LIBS := -framework CoreFoundation
endif

.PHONY: test live-test require-live-test-opt-in scanner-test prompts review-prompts manual-openai-oauth \
	manual-chatgpt-compatibility chatgpt-credential-cache-test \
	openai-web-search-live-test other-openrouter-live-test \
	openrouter-live-test openai-oauth-test \
	openai-oauth-poc-self-test clean

test: $(BUILD_DIR)/model_list_harness $(BUILD_DIR)/catalog_harness $(BUILD_DIR)/sidebar_harness $(PROVIDER_REGISTRY_HARNESS) $(SCANNER_PROFILE_HARNESS) $(DATABASE_QUERY_HARNESS) $(BASH_HARNESS) $(WEBVIEW_HARNESS) $(RESPONSES_HARNESS) $(PROMPT_GENERATOR_HARNESS) $(OPENAI_OAUTH_HARNESS) $(CHATGPT_ADAPTER_HARNESS) $(CHATGPT_COMPATIBILITY_PROBE) $(CALENDAR_HARNESS) | $(TEST_DIR)
	@echo "--- Running Linux shared-core test suite ---"
	@echo "No live provider requests are made by this target."
	@echo " [1/12] RUN  provider_registry_harness"
	$(PROVIDER_REGISTRY_HARNESS)
	@echo " [1/12] PASS provider_registry_harness"
	@echo " [2/12] RUN  scanner_profile_harness"
	$(SCANNER_PROFILE_HARNESS)
	@echo " [2/12] PASS scanner_profile_harness"
	@echo " [3/12] RUN  database_query_harness"
	$(DATABASE_QUERY_HARNESS)
	@echo " [3/12] PASS database_query_harness"
	@echo " [4/12] RUN  bash_harness"
	$(BASH_HARNESS)
	@echo " [4/12] PASS bash_harness"
	@echo " [5/12] RUN  webview_harness"
	STRAPPY_WEBVIEW_PAGE_OUTPUT=$(WEBVIEW_PAGE_FIXTURE) $(WEBVIEW_HARNESS)
	@echo " [5/12] PASS webview_harness"
	@echo " [6/12] RUN  webview_behavior_harness.js"
	$(NODE) webview_behavior_harness.js $(WEBVIEW_PAGE_FIXTURE)
	@echo " [6/12] PASS webview_behavior_harness.js"
	@echo " [7/12] RUN  responses_harness"
	$(RESPONSES_HARNESS)
	@echo " [7/12] PASS responses_harness"
	@echo " [8/12] RUN  prompt_generator_harness"
	$(PROMPT_GENERATOR_HARNESS) $(SHARED_DIR)/Resources --check
	@echo " [8/12] PASS prompt_generator_harness"
	@echo " [9/12] RUN  openai_oauth_harness"
	$(OPENAI_OAUTH_HARNESS)
	@echo " [9/12] PASS openai_oauth_harness"
	@echo " [10/12] RUN  chatgpt_adapter_harness"
	$(CHATGPT_ADAPTER_HARNESS)
	@echo " [10/12] PASS chatgpt_adapter_harness"
	@echo " [11/12] RUN  chatgpt credential-cache self-test"
	$(CHATGPT_COMPATIBILITY_PROBE) --credential-cache-self-test
	@echo " [11/12] PASS chatgpt credential-cache self-test"
	@echo " [12/12] RUN  calendar_harness"
	$(CALENDAR_HARNESS)
	@echo " [12/12] PASS calendar_harness"
	$(BUILD_DIR)/model_list_harness
	$(BUILD_DIR)/catalog_harness
	$(BUILD_DIR)/sidebar_harness
	@echo "--- PASS: all offline Linux shared-core checks completed ---"

require-live-test-opt-in:
	@test "$$STRAPPY_ALLOW_LIVE_PROVIDER_TESTS" = "YES" || \
	  (echo "Refusing live provider requests. Set STRAPPY_ALLOW_LIVE_PROVIDER_TESTS=YES explicitly." >&2; exit 1)

live-test: test
	+$(MAKE) openai-web-search-live-test

scanner-test: $(SCANNER_PROFILE_HARNESS) | $(TEST_DIR)
	$(SCANNER_PROFILE_HARNESS)

# Explicitly manual: these require browser interaction and live ChatGPT usage.
# The standalone OAuth POC never persists tokens. The compatibility probe uses
# an ignored, owner-only cache so repeated runs avoid unnecessary OAuth calls.
manual-openai-oauth: require-live-test-opt-in $(OPENAI_OAUTH_POC)
	$(OPENAI_OAUTH_POC)

manual-chatgpt-compatibility: require-live-test-opt-in $(CHATGPT_COMPATIBILITY_PROBE)
	STRAPPY_CHATGPT_PROBE_CREDENTIAL_PATH="$(STRAPPY_CHATGPT_PROBE_CREDENTIAL_PATH)" $(CHATGPT_COMPATIBILITY_PROBE)

chatgpt-credential-cache-test: $(CHATGPT_COMPATIBILITY_PROBE)
	$(CHATGPT_COMPATIBILITY_PROBE) --credential-cache-self-test

openai-web-search-live-test: require-live-test-opt-in $(CHATGPT_COMPATIBILITY_PROBE)
	STRAPPY_CHATGPT_PROBE_CREDENTIAL_PATH="$(STRAPPY_CHATGPT_PROBE_CREDENTIAL_PATH)" $(CHATGPT_COMPATIBILITY_PROBE) --web-search-live-if-configured

other-openrouter-live-test: require-live-test-opt-in $(OTHER_OPENROUTER_COMPATIBILITY_PROBE)
	env -u APIENDPOINT -u APITOKEN \
	  STRAPPY_OTHER_PROBE_ENV_PATH="$(STRAPPY_OTHER_PROBE_ENV_PATH)" \
	  $(OTHER_OPENROUTER_COMPATIBILITY_PROBE)

openrouter-live-test: require-live-test-opt-in $(OTHER_OPENROUTER_COMPATIBILITY_PROBE)
	env -u APIENDPOINT -u APITOKEN \
	  STRAPPY_OTHER_PROBE_ENV_PATH="$(STRAPPY_OTHER_PROBE_ENV_PATH)" \
	  $(OTHER_OPENROUTER_COMPATIBILITY_PROBE) --openrouter

openai-oauth-poc-self-test: $(OPENAI_OAUTH_POC)
	$(OPENAI_OAUTH_POC) --self-test

openai-oauth-test: $(OPENAI_OAUTH_HARNESS)
	$(OPENAI_OAUTH_HARNESS)

prompts: $(PROMPT_GENERATOR_HARNESS)
	mkdir -p $(PROMPT_OUTPUT_DIR)
	$(PROMPT_GENERATOR_HARNESS) $(SHARED_DIR)/Resources $(PROMPT_OUTPUT_DIR)

review-prompts: $(PROMPT_GENERATOR_HARNESS)
	$(PROMPT_GENERATOR_HARNESS) $(SHARED_DIR)/Resources

$(BUILD_DIR): | $(TEST_DIR)
	mkdir -p $@

$(TEST_DIR):
	mkdir -p $@

$(FONTAWESOME_GENERATED): $(FONTAWESOME_GENERATOR) $(FONTAWESOME_FONT_FILES)
	mkdir -p "$(dir $@)"
	python3 $(FONTAWESOME_GENERATOR) --font-dir "$(FONTAWESOME_FONT_DIR)" --webview-map "$(FONTAWESOME_WEBVIEW_MAP)"

$(DATABASE_QUERY_HARNESS): $(DATABASE_QUERY_HARNESS_SOURCES) $(FONTAWESOME_GENERATED) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(DATABASE_QUERY_HARNESS_SOURCES) $(SQLITE_LIBS) $(THREAD_LIBS) $(PLATFORM_LIBS) -lcurl

$(BASH_HARNESS): $(BASH_HARNESS_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(BASH_HARNESS_SOURCES) $(SQLITE_LIBS) $(THREAD_LIBS) $(PLATFORM_LIBS)

$(WEBVIEW_HARNESS): $(WEBVIEW_HARNESS_SOURCES) $(FONTAWESOME_GENERATED) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(WEBVIEW_HARNESS_SOURCES) $(PLATFORM_LIBS)

$(RESPONSES_HARNESS): $(RESPONSES_HARNESS_SOURCES) $(FONTAWESOME_GENERATED) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -DSTRAPPY_ENABLE_LOOPBACK_HTTP_TESTS=1 $(CFLAGS) -o $@ $(RESPONSES_HARNESS_SOURCES) $(SQLITE_LIBS) $(THREAD_LIBS) $(PLATFORM_LIBS) -lcurl

$(PROMPT_GENERATOR_HARNESS): $(PROMPT_GENERATOR_HARNESS_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(PROMPT_GENERATOR_HARNESS_SOURCES) $(SQLITE_LIBS) $(THREAD_LIBS) $(PLATFORM_LIBS) -lcurl

$(SCANNER_PROFILE_HARNESS): $(SCANNER_PROFILE_HARNESS_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(SCANNER_PROFILE_HARNESS_SOURCES) $(SQLITE_LIBS) $(PLATFORM_LIBS)

$(OPENAI_OAUTH_POC): $(OPENAI_OAUTH_POC_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(OPENAI_OAUTH_POC_SOURCES) $(PLATFORM_LIBS) -lcurl

$(OPENAI_OAUTH_HARNESS): $(OPENAI_OAUTH_HARNESS_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -DSTRAPPY_ENABLE_LOOPBACK_HTTP_TESTS=1 $(CFLAGS) -o $@ $(OPENAI_OAUTH_HARNESS_SOURCES) $(PLATFORM_LIBS) -lcurl

$(CHATGPT_ADAPTER_HARNESS): $(CHATGPT_ADAPTER_HARNESS_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -DSTRAPPY_ENABLE_LOOPBACK_HTTP_TESTS=1 $(CFLAGS) -o $@ $(CHATGPT_ADAPTER_HARNESS_SOURCES) $(PLATFORM_LIBS) -lcurl

$(CHATGPT_COMPATIBILITY_PROBE): $(CHATGPT_COMPATIBILITY_PROBE_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(CHATGPT_COMPATIBILITY_PROBE_SOURCES) $(PLATFORM_LIBS) -lcurl

$(OTHER_OPENROUTER_COMPATIBILITY_PROBE): $(OTHER_OPENROUTER_COMPATIBILITY_PROBE_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(OTHER_OPENROUTER_COMPATIBILITY_PROBE_SOURCES) $(PLATFORM_LIBS) -lcurl

$(PROVIDER_REGISTRY_HARNESS): $(PROVIDER_REGISTRY_HARNESS_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(PROVIDER_REGISTRY_HARNESS_SOURCES) $(PLATFORM_LIBS)

$(CALENDAR_HARNESS): $(CALENDAR_HARNESS_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(CALENDAR_HARNESS_SOURCES) $(PLATFORM_LIBS)

clean:
	python3 -c 'import pathlib,shutil,sys; \
	  p,r=map(lambda s:pathlib.Path(s).resolve(),sys.argv[1:3]); \
	  targets=list(map(pathlib.Path,sys.argv[3:])); \
	  assert all(s and not any(c.isspace() for c in s) for s in sys.argv[1:]), "Build paths must be nonempty and contain no whitespace"; \
	  assert r!=p and r not in p.parents and r!=pathlib.Path.home() and (not r.is_relative_to(p) or r.relative_to(p).parts[0] not in ("source","src",".git","make","tests")), "Unsafe BUILD_ROOT"; \
	  assert all(t.parent.resolve().is_relative_to(r) for t in targets), "Cleanup parent escapes BUILD_ROOT"; \
	  assert all(t.is_symlink() or not any(f.suffix in (".c",".m",".h",".py",".mk") for f in t.rglob("*")) for t in targets), "Cleanup contains source files"; \
	  [(t.unlink() if t.is_symlink() else shutil.rmtree(t,ignore_errors=True)) for t in targets]' "$(PROJECT_ROOT)" "$(BUILD_ROOT)" "$(BUILD_DIR)"

# Optional Foundation tests; install libgnustep-base-dev and an Objective-C
# compiler on Linux. Keep this dependency separate from the portable C suite.
GNUSTEP_OBJC ?= gcc
.PHONY: session-sections-test
session-sections-test:
	@mkdir -p $(BUILD_DIR)
	$(GNUSTEP_OBJC) $$(gnustep-config --objc-flags) -std=gnu99 -I$(SHARED_DIR) -I.. \
		session_sections_harness.m $(SHARED_DIR)/StrappySessionSections.m \
		$(SHARED_DIR)/XPFoundationCalendar.m -o $(BUILD_DIR)/session_sections_harness \
		$$(gnustep-config --base-libs)
	$(BUILD_DIR)/session_sections_harness

SIDEBAR_HARNESS_SOURCES = sidebar_harness.c $(filter-out database_query_harness.c,$(DATABASE_QUERY_HARNESS_SOURCES))
$(BUILD_DIR)/sidebar_harness: $(SIDEBAR_HARNESS_SOURCES) $(FONTAWESOME_GENERATED) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(SIDEBAR_HARNESS_SOURCES) $(SQLITE_LIBS) $(THREAD_LIBS) $(PLATFORM_LIBS) -lcurl

CATALOG_HARNESS_SOURCES = catalog_harness.c $(filter-out database_query_harness.c,$(DATABASE_QUERY_HARNESS_SOURCES))
$(BUILD_DIR)/catalog_harness: $(CATALOG_HARNESS_SOURCES) $(FONTAWESOME_GENERATED) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(CATALOG_HARNESS_SOURCES) $(SQLITE_LIBS) $(THREAD_LIBS) $(PLATFORM_LIBS) -lcurl

# Compile portable C separately so GNUstep's Objective-C flags do not leak into it.
CATALOG_FOUNDATION_C_SOURCES = $(filter-out database_query_harness.c,$(DATABASE_QUERY_HARNESS_SOURCES))
CATALOG_FOUNDATION_OBJECTS = $(addprefix $(BUILD_DIR)/catalog-foundation/,$(notdir $(CATALOG_FOUNDATION_C_SOURCES:.c=.o)))
vpath %.c $(SHARED_DIR) .. $(CJSON_DIR)
$(BUILD_DIR)/catalog-foundation/%.o: %.c
	@mkdir -p $(BUILD_DIR)/catalog-foundation
	$(CC) $(CPPFLAGS) $(CFLAGS) -O2 -c $< -o $@
.PHONY: catalog-foundation-test
catalog-foundation-test: $(FONTAWESOME_GENERATED) $(CATALOG_FOUNDATION_OBJECTS) | $(BUILD_DIR)
	$(GNUSTEP_OBJC) $$(gnustep-config --objc-flags) -std=gnu99 $(CPPFLAGS) \
		catalog_foundation_harness.m $(SHARED_DIR)/FileScanner.m \
		$(CATALOG_FOUNDATION_OBJECTS) \
		-o $(BUILD_DIR)/catalog_foundation_harness $$(gnustep-config --base-libs) \
		$(SQLITE_LIBS) $(THREAD_LIBS) $(PLATFORM_LIBS) -lcurl
	$(BUILD_DIR)/catalog_foundation_harness

MODEL_LIST_HARNESS_SOURCES = model_list_harness.c $(filter-out database_query_harness.c,$(DATABASE_QUERY_HARNESS_SOURCES))
$(BUILD_DIR)/model_list_harness: $(MODEL_LIST_HARNESS_SOURCES) $(FONTAWESOME_GENERATED) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(MODEL_LIST_HARNESS_SOURCES) $(SQLITE_LIBS) $(THREAD_LIBS) $(PLATFORM_LIBS) -lcurl

.PHONY: model-rows-test
model-rows-test: $(FONTAWESOME_GENERATED) $(CATALOG_FOUNDATION_OBJECTS) | $(BUILD_DIR)
	$(GNUSTEP_OBJC) $$(gnustep-config --objc-flags) -std=gnu99 $(CPPFLAGS) \
		model_rows_harness.m $(SHARED_DIR)/StrappyModelRows.m $(CATALOG_FOUNDATION_OBJECTS) \
		-o $(BUILD_DIR)/model_rows_harness $$(gnustep-config --base-libs) \
		$(SQLITE_LIBS) $(THREAD_LIBS) $(PLATFORM_LIBS) -lcurl
	$(BUILD_DIR)/model_rows_harness

.PHONY: daemon-test
daemon-test: $(BUILD_DIR)/strappyd $(BUILD_DIR)/ipc_worker_fixture $(BUILD_DIR)/ipc_client_harness | $(TEST_DIR)
	$(BUILD_DIR)/ipc_client_harness
	python3 daemon_harness.py $(BUILD_DIR)/strappyd
	python3 ipc_harness.py $(BUILD_DIR)/strappyd $(BUILD_DIR)/ipc_worker_fixture

$(BUILD_DIR)/strappyd: ../strappyd.c $(STRAPPY_STORE_SOURCES) $(STRAPPY_EXECUTION_SOURCES) $(STRAPPY_IPC_SOURCES) service_credentials.c | $(BUILD_DIR) daemon-resources
	$(CC) $(CPPFLAGS) $(CFLAGS) -D_GNU_SOURCE -DSTRAPPY_ENABLE_LOOPBACK_HTTP_TESTS=1 $< $(STRAPPY_IPC_SOURCES) $(STRAPPY_STORE_SOURCES) $(STRAPPY_EXECUTION_SOURCES) service_credentials.c $(CJSON_DIR)/cJSON.c -lsqlite3 -pthread -lcurl -lcrypto $(PLATFORM_LIBS) -o $@

test: daemon-test

$(BUILD_DIR)/ipc_worker_fixture: ipc_worker_fixture.c $(STRAPPY_IPC_SOURCES) ../../shared/strappy_ipc.h ../../shared/XPFoundation/strappy_ipc_platform.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -D_GNU_SOURCE $< $(STRAPPY_IPC_SOURCES) -pthread -o $@

$(BUILD_DIR)/ipc_client_harness: ipc_client_harness.c ../../shared/strappy_ipc.c ../../shared/XPFoundation/strappy_ipc_platform.c ../../shared/strappy_ipc.h ../../shared/XPFoundation/strappy_ipc_platform.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -D_GNU_SOURCE ipc_client_harness.c ../../shared/strappy_ipc.c ../../shared/XPFoundation/strappy_ipc_platform.c -o $@

$(BUILD_DIR)/store_harness: store_harness.c $(STRAPPY_STORE_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(STRAPPY_STORE_SOURCES) $(CJSON_DIR)/cJSON.c -lsqlite3 -pthread -o $@

$(BUILD_DIR)/store_reader_harness: store_reader_harness.c $(STRAPPY_STORE_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -USTRAPPY_DB_WRITER -DSTRAPPY_DB_UI=1 $(CFLAGS) $< $(STRAPPY_STORE_SOURCES) $(CJSON_DIR)/cJSON.c -lsqlite3 -pthread -o $@

.PHONY: store-test
store-test: $(BUILD_DIR)/store_harness $(BUILD_DIR)/store_reader_harness
	python3 store_harness.py $(BUILD_DIR)/store_harness $(BUILD_DIR)/store_reader_harness

test: store-test

$(BUILD_DIR)/store_monitor_harness: store_monitor_harness.c $(STRAPPY_STORE_SOURCES) ../../shared/strappy_store_client.c $(ALTIVEC_ROOT)/libs/cocoa-sqlite/ai_store.c $(ALTIVEC_ROOT)/libs/cocoa-sqlite/ai_store.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -USTRAPPY_DB_WRITER -DSTRAPPY_DB_UI=1 $(CFLAGS) -D_GNU_SOURCE $< $(STRAPPY_STORE_SOURCES) ../../shared/strappy_store_client.c ../../shared/strappy_ipc.c ../../shared/XPFoundation/strappy_ipc_platform.c $(CJSON_DIR)/cJSON.c $(ALTIVEC_ROOT)/libs/cocoa-sqlite/ai_store.c -lsqlite3 -pthread -o $@

.PHONY: store-monitor-test
store-monitor-test: $(BUILD_DIR)/strappyd $(BUILD_DIR)/store_monitor_harness
	python3 store_monitor_harness.py $(BUILD_DIR)/strappyd $(BUILD_DIR)/store_monitor_harness

test: store-monitor-test

.PHONY: execution-test
execution-test: $(BUILD_DIR)/strappyd
	python3 execution_harness.py $(BUILD_DIR)/strappyd

test: execution-test

.PHONY: daemon-resources
daemon-resources: | $(TEST_DIR)
	mkdir -p $(TEST_DIR)/daemon-resources
	cp ../../shared/Resources/*.json ../../macOS/Info.plist $(TEST_DIR)/daemon-resources/
	cp /etc/ssl/certs/ca-certificates.crt $(TEST_DIR)/daemon-resources/cacert.pem

$(BUILD_DIR)/run_reader_harness: run_reader_harness.c $(STRAPPY_STORE_SOURCES) ../../shared/strappy_run.c ../strappy_run_execution.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -USTRAPPY_DB_WRITER -DSTRAPPY_DB_UI=1 $(CFLAGS) $< $(STRAPPY_STORE_SOURCES) ../../shared/strappy_run.c ../strappy_run_execution.c $(CJSON_DIR)/cJSON.c -lsqlite3 -pthread -o $@

execution-test: $(BUILD_DIR)/run_reader_harness

.PHONY: mutation-test
mutation-test: $(BUILD_DIR)/strappyd
	python3 mutation_harness.py $(BUILD_DIR)/strappyd

test: mutation-test

$(BUILD_DIR)/control_client_harness: control_client_harness.c $(STRAPPY_STORE_SOURCES) ../../shared/strappy_store_client.c ../../shared/strappy_ipc.c ../../shared/strappy_ipc.h $(ALTIVEC_ROOT)/libs/cocoa-sqlite/ai_store.c $(ALTIVEC_ROOT)/libs/cocoa-sqlite/ai_store.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -USTRAPPY_DB_WRITER -DSTRAPPY_DB_UI=1 $(CFLAGS) -D_GNU_SOURCE $< $(STRAPPY_STORE_SOURCES) ../../shared/strappy_store_client.c ../../shared/strappy_ipc.c ../../shared/XPFoundation/strappy_ipc_platform.c $(CJSON_DIR)/cJSON.c $(ALTIVEC_ROOT)/libs/cocoa-sqlite/ai_store.c -lsqlite3 -pthread -Wl,--wrap=strappy_ipc_send -o $@
.PHONY: control-client-test
control-client-test: $(BUILD_DIR)/control_client_harness
	python3 control_client_harness.py $(BUILD_DIR)/control_client_harness
test: control-client-test

.PHONY: app-boundary-test
app-boundary-test:
	python3 check_app_boundary.py
test: app-boundary-test

# Native host Mac fixture; intentionally separate from the Linux suite.
.PHONY: mac-service-lifecycle-test
mac-service-lifecycle-test:
	bash mac_service_lifecycle_test.sh

$(BUILD_DIR)/auth_harness: auth_harness.c ../strappy_auth.c ../strappy_chatgpt_signin.c ../../shared/XPFoundation/strappy_ipc_platform.c $(STRAPPY_STORE_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -D_GNU_SOURCE $^ $(CJSON_DIR)/cJSON.c -lsqlite3 -pthread -lcurl -lcrypto -o $@
.PHONY: auth-test
auth-test: $(BUILD_DIR)/auth_harness
	$(BUILD_DIR)/auth_harness
test: auth-test official-signin-test official-catalog-test official-responses-test

$(BUILD_DIR)/official_signin_harness: official_signin_harness.c ../strappy_chatgpt_signin.c ../../shared/XPFoundation/strappy_ipc_platform.c ../../shared/strappy_core.c $(CJSON_DIR)/cJSON.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -D_GNU_SOURCE -DSTRAPPY_ENABLE_LOOPBACK_HTTP_TESTS=1 $^ -lcurl -lcrypto -o $@
.PHONY: official-signin-test
official-signin-test: $(BUILD_DIR)/official_signin_harness
	$(BUILD_DIR)/official_signin_harness

OFFICIAL_RESPONSES_SOURCES = official_responses_harness.c $(filter-out responses_harness.c ../strappy_responses.c,$(RESPONSES_HARNESS_SOURCES))
$(BUILD_DIR)/official_responses_harness: $(OFFICIAL_RESPONSES_SOURCES) ../strappy_responses.c $(FONTAWESOME_GENERATED) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $(OFFICIAL_RESPONSES_SOURCES) $(SQLITE_LIBS) $(THREAD_LIBS) $(PLATFORM_LIBS) -lcurl
.PHONY: official-responses-test
official-responses-test: $(BUILD_DIR)/official_responses_harness
	$(BUILD_DIR)/official_responses_harness

$(BUILD_DIR)/official_catalog_harness: official_catalog_harness.c $(STRAPPY_STORE_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(STRAPPY_STORE_SOURCES) $(CJSON_DIR)/cJSON.c -lsqlite3 -pthread -o $@
.PHONY: official-catalog-test
official-catalog-test: $(BUILD_DIR)/official_catalog_harness | $(TEST_DIR)
	python3 -c 'import subprocess, tempfile; from pathlib import Path; d = tempfile.TemporaryDirectory(prefix="official-catalog-", dir="$(TEST_DIR)"); subprocess.run(["$(BUILD_DIR)/official_catalog_harness", str(Path(d.name) / "fixture.sqlite")], check=True)'

$(BUILD_DIR)/store_changes_harness: store_changes_harness.c $(STRAPPY_STORE_SOURCES) ../../shared/strappy_store_client.c $(ALTIVEC_ROOT)/libs/cocoa-sqlite/ai_store.c $(ALTIVEC_ROOT)/libs/cocoa-sqlite/ai_store.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -USTRAPPY_DB_WRITER -DSTRAPPY_DB_UI=1 $(CFLAGS) -D_GNU_SOURCE $< $(STRAPPY_STORE_SOURCES) ../../shared/strappy_ipc.c ../../shared/XPFoundation/strappy_ipc_platform.c $(CJSON_DIR)/cJSON.c $(ALTIVEC_ROOT)/libs/cocoa-sqlite/ai_store.c -lsqlite3 -pthread -o $@
.PHONY: store-changes-test
store-changes-test: $(BUILD_DIR)/store_changes_harness
	$(BUILD_DIR)/store_changes_harness
test: store-changes-test

$(BUILD_DIR)/schema_harness: schema_harness.c $(STRAPPY_STORE_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(STRAPPY_STORE_SOURCES) $(CJSON_DIR)/cJSON.c -lsqlite3 -pthread -o $@
.PHONY: schema-test
schema-test: $(BUILD_DIR)/schema_harness $(BUILD_DIR)/store_reader_harness $(BUILD_DIR)/strappyd
	python3 schema_harness.py $(BUILD_DIR)/schema_harness $(BUILD_DIR)/store_reader_harness $(BUILD_DIR)/strappyd
test: schema-test

$(BUILD_DIR)/session_delete_harness: session_delete_harness.c $(STRAPPY_STORE_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(STRAPPY_STORE_SOURCES) $(CJSON_DIR)/cJSON.c -lsqlite3 -pthread -o $@
.PHONY: session-delete-test
session-delete-test: $(BUILD_DIR)/session_delete_harness | $(TEST_DIR)
	python3 -c 'import subprocess, tempfile; from pathlib import Path; d = tempfile.TemporaryDirectory(prefix="session-delete-", dir="$(TEST_DIR)"); subprocess.run(["$(BUILD_DIR)/session_delete_harness", str(Path(d.name) / "fixture.sqlite")], check=True)'
test: session-delete-test

# Explicit macOS fixture: private classes are faked, actual IPC/policy is tested.
.PHONY: notification-provider-test
notification-provider-test:
	python3 notification_provider_test.py

.PHONY: attention-test
$(BUILD_DIR)/attention_harness: attention_harness.c ../strappy_attention.c ../strappy_notifications.c ../../shared/XPFoundation/strappy_notification_platform.c $(STRAPPY_IPC_SOURCES) $(STRAPPY_STORE_SOURCES) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -D_GNU_SOURCE -DSTRAPPY_ENABLE_LOOPBACK_HTTP_TESTS=1 $^ $(CJSON_DIR)/cJSON.c -lsqlite3 -pthread -o $@
attention-test: $(BUILD_DIR)/attention_harness
	python3 -c 'import tempfile,subprocess; from pathlib import Path; d=tempfile.TemporaryDirectory(prefix="strappy-attention-",dir="/tmp"); subprocess.run(["$(BUILD_DIR)/attention_harness",str(Path(d.name)/"fixture")],check=True)'
test: attention-test

# Recording-only Foundation fixture; run on a Mac, not the Linux host suite.
.PHONY: modern-notifications-test
modern-notifications-test:
	python3 modern_notifications_test.py

/* Offline, disposable databases only. No Keychain or provider access. */
#include "strappy_db.h"
#include "strappy_provider.h"
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"official catalog: line %d: %s (%s)\n",__LINE__,#x,error ? error : ""); exit(1); } } while (0)
static char *error;
static void sql(sqlite3 *db, const char *text)
{
  char *message = NULL;
  if (sqlite3_exec(db,text,NULL,NULL,&message) != SQLITE_OK) {
    fprintf(stderr,"fixture SQL: %s\n",message); sqlite3_free(message); exit(1);
  }
}
static int number(sqlite3 *db, const char *query)
{
  sqlite3_stmt *s = NULL;
  int n;
  CHECK(sqlite3_prepare_v2(db,query,-1,&s,NULL)==SQLITE_OK);
  CHECK(sqlite3_step(s)==SQLITE_ROW);
  n=sqlite3_column_int(s,0); sqlite3_finalize(s); return n;
}
static void expect_models(const char *path, const char *account,
                          const char *first, const char *second)
{
  strappy_model_record_list models;
  strappy_model_record_list_init(&models);
  CHECK(strappy_db_list_models_for_account(path,account,NULL,0,&models,&error));
  CHECK(models.count == (second ? 2U : first ? 1U : 0U));
  if (first) CHECK(!strcmp(models.records[0].wire_model_id,first));
  if (second) CHECK(!strcmp(models.records[1].wire_model_id,second));
  strappy_model_record_list_destroy(&models);
}
int main(int argc, char **argv)
{
  const char *path;
  sqlite3 *db = NULL;
  char *a = NULL, *b = NULL, *zid = NULL, *aid = NULL;
  long long session = 0;
  static const char initial[] = "{\"models\":["
    "{\"slug\":\"zeta\",\"display_name\":\"Zeta\",\"visibility\":\"list\"},"
    "{\"slug\":\"alpha\",\"display_name\":\"Alpha\",\"visibility\":\"list\"},"
    "{\"slug\":\"hidden\",\"display_name\":\"Hidden\",\"visibility\":\"hide\"}]}";
  CHECK(argc==2); path=argv[1];
  CHECK(strappy_db_initialize(path,&error));
  strappy_db_shutdown_connection();
  CHECK(sqlite3_open(path,&db)==SQLITE_OK);
  sql(db,"INSERT INTO provider_accounts(id,provider_id,display_name,created_at_ms,updated_at_ms) "
    "VALUES('legacy-fixture','openai_chatgpt','Existing login',1,1);"
    "INSERT INTO models(id,provider_id,wire_model_id,name,last_seen_at_ms) "
    "VALUES('legacy-model','openai_chatgpt','legacy-wire','Existing model',1);"
    "CREATE INDEX fixture_model_index ON models(name);"
    "CREATE TABLE fixture_updates(id TEXT);"
    "CREATE TRIGGER fixture_model_trigger AFTER UPDATE ON models "
    "BEGIN INSERT INTO fixture_updates VALUES(new.id); END;");
  sqlite3_close(db); db=NULL;
  CHECK(strappy_db_set_model_allowed(path,"legacy-model",1,&error));
  CHECK(strappy_db_set_default_account_model(path,"legacy-fixture","legacy-model",&error));
  CHECK(strappy_db_create_session(path,&session,&error));
  CHECK(session>0);
  strappy_db_shutdown_connection();
  CHECK(sqlite3_open(path,&db)==SQLITE_OK);
  /* Make the exact pre-feature CHECK constraints; reopen to reload SQL.
   * writable_schema is fixture-only, never used by the product migration. */
  sql(db,"DROP TABLE official_account_models; PRAGMA writable_schema=ON;"
    "UPDATE sqlite_master SET sql=replace(sql,',''openai_chatgpt_official''','') "
    "WHERE type='table' AND name IN ('provider_accounts','models');"
    "PRAGMA writable_schema=OFF;"
    "INSERT INTO model_prices(model_id,price_kind,price_decimal) VALUES('orphan-fixture','prompt','0');");
  sqlite3_close(db); db=NULL;
  /* A failed foreign-key check must roll back both rebuilt tables. */
  CHECK(!strappy_db_initialize(path,&error)); free(error); error=NULL;
  strappy_db_shutdown_connection();
  CHECK(sqlite3_open(path,&db)==SQLITE_OK);
  CHECK(number(db,"SELECT count(*) FROM sqlite_master WHERE name IN ('models','provider_accounts') AND sql LIKE '%openai_chatgpt_official%'")==0);
  sql(db,"DELETE FROM model_prices WHERE model_id='orphan-fixture'");
  sqlite3_close(db); db=NULL;
  CHECK(strappy_db_initialize(path,&error));
  CHECK(strappy_db_initialize(path,&error)); /* Idempotent. */
  CHECK(strappy_db_check_reader(path,&error));
  CHECK(sqlite3_open(path,&db)==SQLITE_OK);
  CHECK(number(db,"PRAGMA user_version")==1);
  CHECK(number(db,"SELECT count(*) FROM provider_accounts WHERE id='legacy-fixture' AND display_name='Existing login'")==1);
  CHECK(number(db,"SELECT count(*) FROM sessions WHERE provider_account_id='legacy-fixture' AND model_id='legacy-model'")==1);
  CHECK(number(db,"SELECT count(*) FROM app_preferences WHERE default_provider_account_id='legacy-fixture' AND default_model_id='legacy-model'")==1);
  CHECK(number(db,"SELECT count(*) FROM sqlite_master WHERE name IN ('fixture_model_index','fixture_model_trigger')")==2);
  sql(db,"UPDATE models SET name=name WHERE id='legacy-model'");
  CHECK(number(db,"SELECT count(*) FROM fixture_updates WHERE id='legacy-model'")==1);
  sqlite3_close(db); db=NULL;
  CHECK(strappy_db_create_provider_account(path,STRAPPY_PROVIDER_OPENAI_OFFICIAL,"Official A",NULL,&a,&error));
  CHECK(strappy_db_create_provider_account(path,STRAPPY_PROVIDER_OPENAI_OFFICIAL,"Official B",NULL,&b,&error));
  CHECK(strappy_db_save_official_models_json(path,a,initial,&error));
  expect_models(path,a,"zeta","alpha"); expect_models(path,b,NULL,NULL);
  CHECK(strappy_db_save_official_models_json(path,b,"{\"models\":[{\"slug\":\"alpha\",\"display_name\":\"Alpha\",\"visibility\":\"list\"}]}",&error));
  expect_models(path,b,"alpha",NULL);
  zid=strappy_provider_model_identifier(STRAPPY_PROVIDER_OPENAI_OFFICIAL,"zeta",&error);
  aid=strappy_provider_model_identifier(STRAPPY_PROVIDER_OPENAI_OFFICIAL,"alpha",&error);
  CHECK(zid && aid);
  CHECK(strappy_db_set_model_allowed(path,zid,1,&error));
  CHECK(strappy_db_set_model_allowed(path,aid,1,&error));
  CHECK(!strappy_db_set_default_account_model(path,b,zid,&error)); free(error); error=NULL;
  CHECK(strappy_db_set_default_account_model(path,a,zid,&error));
  CHECK(!strappy_db_save_official_models_json(path,a,"{\"models\":[{\"slug\":\"bad\"}]}",&error)); free(error); error=NULL;
  expect_models(path,a,"zeta","alpha");
  CHECK(!strappy_db_save_official_models_json(path,a,"{\"models\":[{\"slug\":\"zeta\",\"display_name\":\"Z\",\"visibility\":\"list\"},{\"slug\":\"zeta\",\"display_name\":\"Z\",\"visibility\":\"list\"}]}",&error)); free(error); error=NULL;
  expect_models(path,a,"zeta","alpha");
  CHECK(strappy_db_save_official_models_json(path,a,"{\"models\":[]}",&error));
  expect_models(path,a,NULL,NULL); expect_models(path,b,"alpha",NULL);
  CHECK(!strappy_db_set_default_account_model(path,a,aid,&error)); free(error); error=NULL;
  CHECK(sqlite3_open(path,&db)==SQLITE_OK);
  CHECK(number(db,"SELECT count(*) FROM models WHERE provider_id='openai_chatgpt_official'")==2);
  CHECK(number(db,"SELECT count(*) FROM models WHERE provider_id='openai_chatgpt_official' AND catalog_active=1")==1);
  CHECK(number(db,"SELECT count(*) FROM sessions WHERE provider_account_id='legacy-fixture' AND model_id='legacy-model'")==1);
  CHECK(number(db,"SELECT count(*) FROM pragma_foreign_key_check")==0);
  sqlite3_close(db);
  free(a); free(b); free(zid); free(aid);
  strappy_db_shutdown_connection();
  puts("official_catalog_harness: upgrade rollback/idempotence, legacy session/default preservation, indexes/triggers, per-account order/isolation, hidden models, invalid import rollback and retired model identities passed");
  return 0;
}

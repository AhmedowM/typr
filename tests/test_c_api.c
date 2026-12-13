#include <typr.h>

#include <stdio.h>
#include <string.h>

static int g_failed = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #cond); \
            ++g_failed;                                                      \
        }                                                                    \
    } while (0)

typedef struct EventCounter {
    int started;
    int keystrokes;
    int finished;
    int stopped;
} EventCounter;

static void on_c_event(const TyprEvent* ev, void* user_data) {
    EventCounter* c = (EventCounter*)user_data;
    if (ev->type == TYPR_EVENT_STARTED) ++c->started;
    else if (ev->type == TYPR_EVENT_KEYSTROKE) ++c->keystrokes;
    else if (ev->type == TYPR_EVENT_FINISHED) ++c->finished;
    else if (ev->type == TYPR_EVENT_STOPPED) ++c->stopped;
}

int main(void) {
    CHECK(typr_version() != NULL && strlen(typr_version()) > 0);
    CHECK(strcmp(typr_error_to_string(TYPR_OK), "no error") == 0);

    TyprLogger* logger = typr_logger_create(TYPR_LOG_WARNING, false);
    CHECK(logger != NULL);
    CHECK(typr_logger_get_level(logger) == TYPR_LOG_WARNING);

    TyprContentProvider* provider = typr_content_from_string("hi!");
    CHECK(provider != NULL);

    TyprRepository* repo = typr_repo_create_memory();
    CHECK(repo != NULL);

    TyprEngineConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mode = TYPR_MODE_STRICT;
    cfg.timer_start = TYPR_TIMER_ON_FIRST_KEY;
    cfg.content_provider = provider;
    cfg.auto_save_repo = repo;
    cfg.auto_save_enabled = true;
    cfg.logger = logger;

    TyprEngine* engine = typr_engine_create(&cfg);
    CHECK(engine != NULL);

    /* Destroy provider/logger BEFORE engine to prove shared_ptr lifetime safety across C ABI! */
    typr_content_destroy(provider);
    typr_logger_destroy(logger);

    EventCounter counter = {0, 0, 0, 0};
    uint64_t sub = typr_engine_on_event(engine, on_c_event, &counter);
    CHECK(sub != 0);

    CHECK(typr_engine_start(engine) == TYPR_OK);
    CHECK(typr_engine_get_state(engine) == TYPR_STATE_RUNNING);

    typr_engine_key_press(engine, 'h');
    typr_engine_key_press(engine, 'i');

    TyprSnapshot* snap = typr_engine_get_snapshot(engine);
    CHECK(snap != NULL);
    CHECK(strcmp(typr_snapshot_text(snap), "hi!") == 0);
    CHECK(typr_snapshot_length(snap) == 3);
    CHECK(typr_snapshot_cursor_index(snap) == 2);
    CHECK(typr_snapshot_expected_char(snap) == '!');
    typr_snapshot_destroy(snap);

    typr_engine_key_press_utf8(engine, "!");
    CHECK(typr_engine_get_state(engine) == TYPR_STATE_IDLE);
    CHECK(typr_engine_get_stop_cause(engine) == TYPR_STOP_FINISHED);
    CHECK(counter.started == 1);
    CHECK(counter.keystrokes == 3);
    CHECK(counter.finished == 1);
    CHECK(counter.stopped == 1);

    /* Verify auto-saved session + cross-DLL safe typr_sessions_free() */
    size_t count = 0;
    TyprSessionData* rows = typr_repo_get_all(repo, &count);
    CHECK(count == 1 && rows != NULL);
    if (rows) {
        CHECK(strcmp(rows[0].mode, "strict") == 0);
        CHECK(rows[0].correct_chars == 3);
    }
    typr_sessions_free(rows);

    typr_engine_off_event(engine, sub);
    typr_engine_destroy(engine);
    typr_repo_destroy(repo);

    if (g_failed == 0) {
        printf("typr_test_c_api: ALL PASSED\n");
        return 0;
    }
    fprintf(stderr, "typr_test_c_api: %d FAILED\n", g_failed);
    return 1;
}

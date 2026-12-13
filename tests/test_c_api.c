#include <typr.h>

#include <stdio.h>
#include <string.h>

static int g_failed = 0;

#define CHECK(cond)                                                               \
    do {                                                                          \
        if (!(cond)) {                                                            \
            fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #cond);     \
            ++g_failed;                                                           \
        }                                                                         \
    } while (0)

typedef struct EventCounts {
    int ready;
    int started;
    int finished;
    int keystrokes;
    int words_completed;
    TyprFinishReason last_reason;
} EventCounts;

static void on_event(const TyprEvent* ev, void* user_data) {
    EventCounts* c = (EventCounts*)user_data;
    switch (ev->type) {
        case TYPR_EVENT_READY:          c->ready++; break;
        case TYPR_EVENT_STARTED:        c->started++; break;
        case TYPR_EVENT_FINISHED:
            c->finished++;
            c->last_reason = ev->finish_reason;
            break;
        case TYPR_EVENT_KEYSTROKE:      c->keystrokes++; break;
        case TYPR_EVENT_WORD_COMPLETED: c->words_completed++; break;
        default: break;
    }
}

static void test_quote_and_word_snapshot(void) {
    CHECK(typr_version() != NULL && strlen(typr_version()) > 0);

    TyprContentProvider* provider = typr_content_from_quote("hi ok", "Book", "Author");
    CHECK(provider != NULL);

    TyprRepository* repo = typr_repo_create_memory();
    CHECK(repo != NULL);

    TyprEngineConfig cfg = {0};
    cfg.test_mode.kind = TYPR_TEST_QUOTE;
    cfg.stop_on_error = TYPR_STOP_ON_ERROR_OFF;
    cfg.confidence_mode = TYPR_CONFIDENCE_OFF;
    cfg.content_provider = provider;
    cfg.auto_save_repo = repo;
    cfg.auto_save_enabled = true;

    TyprEngine* engine = typr_engine_create(&cfg);
    CHECK(engine != NULL);

    EventCounts counts = {0};
    uint64_t sub = typr_engine_on_event(engine, on_event, &counts);
    CHECK(sub != 0);

    CHECK(typr_engine_start(engine) == TYPR_OK);
    CHECK(typr_engine_get_state(engine) == TYPR_STATE_READY);
    CHECK(counts.ready == 1);

    // Type "hix" (1 extra), then Space
    typr_engine_key_press(engine, 'h');
    typr_engine_key_press(engine, 'i');
    typr_engine_key_press(engine, 'x');
    CHECK(typr_engine_get_state(engine) == TYPR_STATE_RUNNING);
    CHECK(counts.started == 1);

    TyprSnapshot* mid = typr_engine_get_snapshot(engine);
    CHECK(mid != NULL);
    CHECK(typr_snapshot_word_count(mid) == 2);
    CHECK(strcmp(typr_snapshot_word_target(mid, 0), "hi") == 0);
    CHECK(strcmp(typr_snapshot_word_typed(mid, 0), "hix") == 0);
    CHECK(typr_snapshot_word_char_state(mid, 0, 0) == TYPR_CHAR_CORRECT);
    CHECK(typr_snapshot_word_char_state(mid, 0, 2) == TYPR_CHAR_EXTRA);
    CHECK(strcmp(typr_snapshot_quote_source(mid), "Book") == 0);
    CHECK(strcmp(typr_snapshot_quote_author(mid), "Author") == 0);
    typr_snapshot_destroy(mid);

    typr_engine_key_press(engine, ' ');
    typr_engine_key_press(engine, 'o');
    typr_engine_key_press(engine, 'k');

    CHECK(typr_engine_get_state(engine) == TYPR_STATE_FINISHED);
    CHECK(typr_engine_get_finish_reason(engine) == TYPR_FINISH_COMPLETED);
    CHECK(counts.finished == 1);
    CHECK(counts.last_reason == TYPR_FINISH_COMPLETED);
    CHECK(counts.words_completed == 2);

    // Verify auto-saved session in memory repository
    CHECK(typr_repo_get_count(repo) == 1);
    size_t count = 0;
    TyprSessionData* all = typr_repo_get_all(repo, &count);
    CHECK(all != NULL && count == 1);
    CHECK(strcmp(all[0].mode, "quote") == 0);
    CHECK(all[0].extra_chars == 1);
    typr_sessions_free(all);

    typr_engine_off_event(engine, sub);
    typr_engine_destroy(engine);
    typr_repo_destroy(repo);
    typr_content_destroy(provider);
}

static void test_zen_and_backspace_word(void) {
    TyprEngineConfig cfg = {0};
    cfg.test_mode.kind = TYPR_TEST_ZEN;

    TyprEngine* engine = typr_engine_create(&cfg);
    CHECK(engine != NULL);
    CHECK(typr_engine_start(engine) == TYPR_OK);

    typr_engine_key_press(engine, 'a');
    typr_engine_key_press(engine, 'b');
    typr_engine_backspace_word(engine);

    TyprSnapshot* snap = typr_engine_get_snapshot(engine);
    CHECK(typr_snapshot_active_char_index(snap) == 0);
    typr_snapshot_destroy(snap);

    CHECK(typr_engine_stop(engine) == TYPR_OK);
    CHECK(typr_engine_get_finish_reason(engine) == TYPR_FINISH_STOPPED);
    typr_engine_destroy(engine);
}

static void test_sudden_death_and_pb_by_mode(void) {
    TyprContentProvider* provider = typr_content_from_string("hello world");
    TyprEngineConfig cfg = {0};
    cfg.test_mode.kind = TYPR_TEST_WORDS;
    cfg.test_mode.word_count = 2;
    cfg.rules.sudden_death = true;
    cfg.content_provider = provider;

    TyprEngine* engine = typr_engine_create(&cfg);
    CHECK(engine != NULL);
    CHECK(typr_engine_start(engine) == TYPR_OK);
    typr_engine_key_press(engine, 'h');
    typr_engine_key_press(engine, 'z'); // wrong -> sudden death
    CHECK(typr_engine_get_state(engine) == TYPR_STATE_FINISHED);
    CHECK(typr_engine_get_finish_reason(engine) == TYPR_FINISH_FAILED);
    typr_engine_destroy(engine);
    typr_content_destroy(provider);

    TyprRepository* repo = typr_repo_create_memory();
    TyprSessionData d = {0};
    memcpy(d.mode, "time:15", 8);
    d.wpm = 102.5;
    CHECK(typr_repo_save_session(repo, &d) > 0);
    TyprSessionData best = {0};
    CHECK(typr_repo_get_best_wpm_by_mode(repo, "time:15", &best));
    CHECK(best.wpm > 102.0);

    TyprKeyStat ks[2] = {
        { 'a', 10, 1, 800.0 },
        { 'z', 4, 2, 600.0 },
    };
    CHECK(typr_repo_record_key_stats(repo, ks, 2) == TYPR_OK);
    size_t ks_count = 0;
    TyprKeyStat* loaded_ks = typr_repo_get_key_stats(repo, &ks_count);
    CHECK(loaded_ks != NULL && ks_count == 2);
    CHECK(loaded_ks[0].codepoint == 'a' && loaded_ks[0].hits == 10);
    typr_key_stats_free(loaded_ks);
    CHECK(typr_repo_clear_key_stats(repo) == TYPR_OK);
    typr_repo_destroy(repo);

    TyprContentProvider* base = typr_content_from_string("cat dog zebra quiz");
    uint32_t weak_cp[1] = { 'z' };
    TyprContentProvider* weak = typr_content_weak_keys(base, weak_cp, 1);
    CHECK(weak != NULL);
    typr_content_destroy(weak);
    typr_content_destroy(base);
}

int main(void) {
    test_quote_and_word_snapshot();
    test_zen_and_backspace_word();
    test_sudden_death_and_pb_by_mode();

    if (g_failed == 0) {
        printf("typr_test_c_api: ALL PASSED\n");
        return 0;
    }
    fprintf(stderr, "typr_test_c_api: %d FAILED\n", g_failed);
    return 1;
}

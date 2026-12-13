#include <typr.h>

#include <stdio.h>
#include <string.h>

static void on_event(const TyprEvent* ev, void* user_data) {
    (void)user_data;
    if (ev->type == TYPR_EVENT_FINISHED) {
        printf("Finished! WPM=%.1f Raw=%.1f Accuracy=%.1f%% Consistency=%.1f%% (%u/%u/%u/%u)\n",
               ev->stats.wpm,
               ev->stats.wpm_raw,
               ev->stats.accuracy,
               ev->stats.consistency,
               ev->stats.chars.correct,
               ev->stats.chars.incorrect,
               ev->stats.chars.extra,
               ev->stats.chars.missed);
    }
}

int main(void) {
    printf("libtypr version: %s\n", typr_version());

    TyprContentProvider* provider = typr_content_from_string("hello world");
    if (!provider) {
        fprintf(stderr, "Failed to create provider: %s\n", typr_last_error());
        return 1;
    }

    TyprEngineConfig cfg = {0};
    cfg.test_mode.kind = TYPR_TEST_WORDS;
    cfg.test_mode.word_count = 2;
    cfg.stop_on_error = TYPR_STOP_ON_ERROR_OFF;
    cfg.confidence_mode = TYPR_CONFIDENCE_OFF;
    cfg.content_provider = provider;

    TyprEngine* engine = typr_engine_create(&cfg);
    if (!engine) {
        fprintf(stderr, "Failed to create engine: %s\n", typr_last_error());
        typr_content_destroy(provider);
        return 1;
    }

    uint64_t sub = typr_engine_on_event(engine, on_event, NULL);
    if (typr_engine_start(engine) != TYPR_OK) {
        fprintf(stderr, "Start failed: %s\n", typr_last_error());
        typr_engine_destroy(engine);
        typr_content_destroy(provider);
        return 1;
    }

    const char* input = "hello world";
    for (size_t i = 0; i < strlen(input); ++i) {
        typr_engine_key_press(engine, (uint32_t)(unsigned char)input[i]);
    }

    typr_engine_off_event(engine, sub);
    typr_engine_destroy(engine);
    typr_content_destroy(provider);
    return 0;
}

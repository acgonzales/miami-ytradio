#pragma once

#include <stdbool.h>

#define MIAMI_WEB_URL "http://127.0.0.1:9201/"
#define RADIO_VOLUME_MAX 200
#define RADIO_QUEUE_ROWS 12

struct radio_status {
    char title[384];
    char artist[256];
    char state[192];
    int pos;
    int duration;
    int volume;
    bool spanish;
    bool paused;
    bool stopped;
    bool shuffle;
    bool has_track;
};

struct radio_queue_item {
    char title[224];
    char artist[192];
};

struct radio_queue {
    struct radio_queue_item rows[RADIO_QUEUE_ROWS];
    int count;
    int total;
    int offset;
    int current;
    bool station;
};

bool radio_status_get(struct radio_status *status, struct radio_queue *queue, int offset);
bool radio_action(const char *action, int value);

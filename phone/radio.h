#pragma once

#include <stdbool.h>

#define MIAMI_WEB_URL "http://127.0.0.1:9201/"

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

bool radio_status_get(struct radio_status *status);
bool radio_action(const char *action, int value);

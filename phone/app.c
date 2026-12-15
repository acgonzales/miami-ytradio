#include "phone.h"
#include "app_gen.h"
#include "radio.h"

#include <pthread.h>
#include <stdio.h>

enum command { NONE, PREVIOUS, NEXT, TOGGLE, VOLUME_DOWN, VOLUME_UP, SHUFFLE };

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t work = PTHREAD_COND_INITIALIZER;
static struct radio_status last;
static enum command pending;
static bool online, refresh, busy, command_failed, worker_ready;
static double next_poll;

static bool send_command(enum command command, const struct radio_status *status) {
    switch (command) {
    case PREVIOUS: return radio_action("prev", 0);
    case NEXT: return radio_action("next", 0);
    case TOGGLE: return radio_action(status->stopped || status->paused ? "resume" : "pause", 0);
    case VOLUME_DOWN: return radio_action("volume", status->volume > 5 ? status->volume - 5 : 0);
    case VOLUME_UP: return radio_action("volume", status->volume < 95 ? status->volume + 5 : 100);
    case SHUFFLE: return radio_action("shuffle", -1);
    default: return false;
    }
}

static void *radio_worker(void *unused) {
    (void)unused;
    pthread_mutex_lock(&lock);
    for (;;) {
        while (!refresh && pending == NONE) pthread_cond_wait(&work, &lock);
        enum command command = pending;
        struct radio_status status = last;
        refresh = false;
        pending = NONE;
        pthread_mutex_unlock(&lock);

        bool ok = command == NONE || send_command(command, &status);
        bool available = radio_status_get(&status);

        pthread_mutex_lock(&lock);
        if (available) last = status;
        online = available;
        if (command != NONE) {
            busy = false;
            command_failed = !ok;
        }
    }
    return NULL;
}

static void render(void) {
    pthread_mutex_lock(&lock);
    struct radio_status status = last;
    bool available = online;
    bool enabled = online && !busy;
    bool failed = command_failed;
    pthread_mutex_unlock(&lock);

    const char *message = status.state;
    if (!available) message = "Miami YTRadio offline / sin conexión";
    else if (failed) message = status.spanish ? "No se aplicó el control" : "Control failed";
    else if (status.paused || status.stopped) message = status.spanish ? "En pausa" : "Paused";

    phone_text(0, available && *status.title ? status.title : "Miami YTRadio");
    phone_text(1, available ? status.artist : "");
    phone_text(4, message);
    phone_text(7, available ? (status.spanish ? (status.shuffle ? "Aleatorio sí" : "Aleatorio no")
                                             : (status.shuffle ? "Shuffle on" : "Shuffle off")) : "–");
    phone_text(8, status.spanish ? "Abrir controles" : "Open controls");

    int duration = available ? status.duration : 0;
    int pos = status.pos <= duration ? status.pos : duration;
    char label[48];
    if (duration > 0)
        snprintf(label, sizeof label, "%d:%02d / %d:%02d", pos / 60, pos % 60, duration / 60, duration % 60);
    phone_text(2, duration > 0 ? label : "–:––");
    snprintf(label, sizeof label, "%d%%", status.volume);
    phone_text(6, available ? label : "–");

    phone_int(0, pos);
    phone_int(1, enabled);
    phone_int(2, duration);
    phone_int(4, enabled && status.has_track);
}

void app_init(void) {
    pthread_t thread;
    worker_ready = pthread_create(&thread, NULL, radio_worker, NULL) == 0;
    if (worker_ready) pthread_detach(thread);
    else phone_log("Could not start the radio HTTP worker");
    render();
}

void app_tick(double now) {
    if (!worker_ready || !phone_shown()) return;
    if (now >= next_poll) {
        pthread_mutex_lock(&lock);
        if (!busy) {
            refresh = true;
            pthread_cond_signal(&work);
        }
        pthread_mutex_unlock(&lock);
        next_poll = now + 1.5;
    }
    render();
}

void app_event(int ev) {
    if (ev == PHONE_EV_SHOWN) {
        next_poll = 0;
        return;
    }
    if (ev == EV_WEB) {
        if (phone_open_url(MIAMI_WEB_URL) < 0)
            phone_notify("Miami YTRadio · http://<PS5 IP>:9201/");
        return;
    }

    enum command command;
    switch (ev) {
    case EV_PREV: command = PREVIOUS; break;
    case EV_NEXT: command = NEXT; break;
    case EV_TOGGLE: command = TOGGLE; break;
    case EV_VOLUME | PHONE_EV_LEFT: command = VOLUME_DOWN; break;
    case EV_VOLUME: command = VOLUME_UP; break;
    case EV_SHUFFLE: command = SHUFFLE; break;
    default: return;
    }
    pthread_mutex_lock(&lock);
    if (online && !busy) {
        pending = command;
        busy = true;
        command_failed = false;
        pthread_cond_signal(&work);
    }
    pthread_mutex_unlock(&lock);
}

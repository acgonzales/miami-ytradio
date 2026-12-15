#include "phone.h"
#include "app_gen.h"
#include "radio.h"

#include <pthread.h>
#include <stdio.h>

enum command { NONE, PREVIOUS, NEXT, TOGGLE, SEEK_BACK, SEEK_FORWARD, VOLUME_DOWN, VOLUME_UP, SHUFFLE,
               QUEUE_TRACK, STATION_CHAPTER };

enum { SEEK_STEP = 15, VOLUME_STEP = 5 };
enum { PAGE_PLAYER, PAGE_QUEUE, PAGE_WEB };

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t work = PTHREAD_COND_INITIALIZER;
static struct radio_status last;
static struct radio_queue last_queue;
static enum command pending;
static int pending_index;
static bool online, refresh, busy, command_failed, worker_ready;
static bool want_queue, queue_ready;
static int queue_offset = -1;
static double next_poll;

static bool send_command(enum command command, int index, const struct radio_status *status) {
    switch (command) {
    case PREVIOUS: return radio_action("prev", 0);
    case NEXT: return radio_action("next", 0);
    case TOGGLE: return radio_action(status->stopped || status->paused ? "resume" : "pause", 0);
    case SEEK_BACK:
    case SEEK_FORWARD: {
        if (!status->has_track || status->duration <= 0) return false;
        int end = status->duration - 1;
        int pos = status->pos < end ? status->pos : end;
        if (command == SEEK_BACK) pos -= pos >= SEEK_STEP ? SEEK_STEP : pos;
        else pos += end - pos >= SEEK_STEP ? SEEK_STEP : end - pos;
        return radio_action("seek", pos);
    }
    case VOLUME_DOWN:
        return radio_action("volume", status->volume >= VOLUME_STEP ? status->volume - VOLUME_STEP : 0);
    case VOLUME_UP:
        return radio_action("volume", status->volume <= RADIO_VOLUME_MAX - VOLUME_STEP
                            ? status->volume + VOLUME_STEP : RADIO_VOLUME_MAX);
    case SHUFFLE: return radio_action("shuffle", -1);
    case QUEUE_TRACK: return radio_action("play", index);
    case STATION_CHAPTER: return radio_action("stsong", index);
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
        int index = pending_index;
        bool read_queue = want_queue;
        int offset = queue_offset;
        refresh = false;
        pending = NONE;
        pthread_mutex_unlock(&lock);

        struct radio_queue queue = {0};
        bool ok = command == NONE || send_command(command, index, &status);
        bool available = radio_status_get(&status, read_queue ? &queue : NULL, offset);

        pthread_mutex_lock(&lock);
        if (available) last = status;
        online = available;
        if (read_queue && want_queue && offset == queue_offset) {
            queue_ready = available;
            if (available) {
                last_queue = queue;
                queue_offset = queue.offset;
            }
        }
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
    bool show_queue = want_queue;
    bool have_queue = queue_ready && available;
    struct radio_queue queue;
    if (show_queue && have_queue) queue = last_queue;
    pthread_mutex_unlock(&lock);

    const char *message = status.state;
    if (!available) message = "Miami YTRadio offline / sin conexión";
    else if (failed) message = status.spanish ? "No se aplicó el control" : "Control failed";
    else if (status.stopped) message = status.spanish ? "Detenido" : "Stopped";
    else if (status.paused) message = status.spanish ? "En pausa" : "Paused";

    phone_text(0, available && *status.title ? status.title : "Miami YTRadio");
    phone_text(1, available ? status.artist : "");
    phone_text(4, message);
    phone_text(5, !available || status.paused || status.stopped
                    ? (status.spanish ? "Reproducir" : "Play")
                    : (status.spanish ? "Pausar" : "Pause"));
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
    phone_int(5, enabled && status.has_track && duration > 0);
    if (!show_queue) return;

    int rows = have_queue ? queue.count : 0;
    for (int i = 0; i < rows; i++) {
        const struct radio_queue_item *row = &queue.rows[i];
        phone_list_row(0, i, queue.offset + i == queue.current ? 1 : 0, row->title, row->artist);
    }
    phone_list_count(0, rows);
    if (rows)
        snprintf(label, sizeof label, "%d–%d / %d", queue.offset + 1, queue.offset + rows, queue.total);
    phone_text(9, rows ? label : "–");
    phone_int(6, have_queue && queue.total > RADIO_QUEUE_ROWS && enabled);
}

void app_init(void) {
    pthread_t thread;
    worker_ready = pthread_create(&thread, NULL, radio_worker, NULL) == 0;
    if (worker_ready) pthread_detach(thread);
    else phone_log("Could not start the radio HTTP worker");
    render();
}

void app_tick(double now) {
    if (!worker_ready || phone_shown() != 1) return;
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
    if (ev == PHONE_EV_PAGE(PAGE_PLAYER) || ev == PHONE_EV_PAGE(PAGE_QUEUE) ||
        ev == PHONE_EV_PAGE(PAGE_WEB)) {
        pthread_mutex_lock(&lock);
        want_queue = ev == PHONE_EV_PAGE(PAGE_QUEUE);
        queue_ready = false;
        queue_offset = -1;
        pthread_mutex_unlock(&lock);
        next_poll = 0;
        return;
    }
    if (ev == EV_WEB) {
        if (phone_open_url(MIAMI_WEB_URL) < 0)
            phone_notify("Miami YTRadio · http://<PS5 IP>:9201/");
        return;
    }
    if (ev == EV_QUEUE_DELTA || ev == (EV_QUEUE_DELTA | PHONE_EV_LEFT)) {
        pthread_mutex_lock(&lock);
        if (online && want_queue && queue_ready && !busy) {
            int change = ev == EV_QUEUE_DELTA ? RADIO_QUEUE_ROWS : -RADIO_QUEUE_ROWS;
            int offset = last_queue.offset + change;
            if (offset >= 0 && offset < last_queue.total) {
                queue_offset = offset;
                queue_ready = false;
                refresh = true;
                pthread_cond_signal(&work);
            }
        }
        pthread_mutex_unlock(&lock);
        return;
    }

    enum command command;
    int row = -1;
    switch (ev) {
    case EV_PREV: command = PREVIOUS; break;
    case EV_NEXT: command = NEXT; break;
    case EV_TOGGLE: command = TOGGLE; break;
    case EV_SEEK | PHONE_EV_LEFT: command = SEEK_BACK; break;
    case EV_SEEK: command = SEEK_FORWARD; break;
    case EV_VOLUME | PHONE_EV_LEFT: command = VOLUME_DOWN; break;
    case EV_VOLUME: command = VOLUME_UP; break;
    case EV_SHUFFLE: command = SHUFFLE; break;
    default:
        if (!PHONE_EV_IS_ROW(ev)) return;
        row = PHONE_EV_ROW_OF(ev);
        command = QUEUE_TRACK;
    }
    pthread_mutex_lock(&lock);
    if (online && !busy && (row < 0 || (want_queue && queue_ready && row < last_queue.count))) {
        if (row >= 0) {
            pending_index = last_queue.offset + row;
            if (last_queue.station) command = STATION_CHAPTER;
        }
        pending = command;
        busy = true;
        command_failed = false;
        pthread_cond_signal(&work);
    }
    pthread_mutex_unlock(&lock);
}

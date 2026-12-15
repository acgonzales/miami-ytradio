#include "radio.h"
#include "yyjson.h"

#include <arpa/inet.h>
#include <limits.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define RADIO_PORT 9201
// The status API includes the queue. Keep a bound for large playlists.
#define MAX_RESPONSE (2 * 1024 * 1024)

static bool send_request(int fd, const char *request) {
    size_t remaining = strlen(request);
    while (remaining) {
        ssize_t sent = send(fd, request, remaining, MSG_NOSIGNAL);
        if (sent <= 0) return false;
        request += sent;
        remaining -= (size_t)sent;
    }
    return true;
}

static char *read_response(int fd) {
    char chunk[4096];
    char *response = NULL;
    size_t length = 0;
    size_t capacity = 0;
    for (;;) {
        ssize_t count = recv(fd, chunk, sizeof chunk, 0);
        if (count == 0) break;
        if (count < 0 || (size_t)count > MAX_RESPONSE - length) goto fail;
        size_t needed = length + (size_t)count + 1;
        if (needed > capacity) {
            size_t next = capacity ? capacity * 2 : sizeof chunk + 1;
            if (next < needed) next = needed;
            if (next > MAX_RESPONSE + 1) next = MAX_RESPONSE + 1;
            char *expanded = realloc(response, next);
            if (!expanded) goto fail;
            response = expanded;
            capacity = next;
        }
        memcpy(response + length, chunk, (size_t)count);
        length += (size_t)count;
        response[length] = '\0';
    }
    if (response) return response;
fail:
    free(response);
    return NULL;
}

static yyjson_doc *request_json(const char *request) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return NULL;

    struct timeval timeout = {.tv_sec = 2};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
    struct sockaddr_in addr = {
        .sin_family = AF_INET, .sin_port = htons(RADIO_PORT),
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
    };
    char *response = NULL;
    if (connect(fd, (struct sockaddr *)&addr, sizeof addr) == 0 && send_request(fd, request))
        response = read_response(fd);
    close(fd);
    if (!response) return NULL;
    char *body = strstr(response, "\r\n\r\n");
    yyjson_doc *doc = NULL;
    if (body && strncmp(response, "HTTP/1.1 200 ", 13) == 0) {
        body += 4;
        doc = yyjson_read(body, strlen(body), 0);
    }
    free(response);
    return doc;
}

static const char *get_text(yyjson_val *obj, const char *key) {
    const char *text = yyjson_get_str(yyjson_obj_get(obj, key));
    return text ? text : "";
}

static int get_number(yyjson_val *obj, const char *key, int max) {
    int64_t value = yyjson_get_sint(yyjson_obj_get(obj, key));
    return value < 0 ? 0 : value > max ? max : (int)value;
}

static void copy_text(char *out, size_t size, const char *text) {
    size_t length = strlen(text);
    if (length >= size) {
        length = size - 1;
        while (length && ((unsigned char)text[length] & 0xc0) == 0x80) length--;
    }
    for (size_t i = 0; i < length; i++) {
        unsigned char c = (unsigned char)text[i];
        out[i] = (c < 32 || c == '~') ? ' ' : text[i];
    }
    out[length] = '\0';
}

static void read_queue(struct radio_queue *out, yyjson_val *root, yyjson_val *tracks, int offset) {
    yyjson_val *chapters = yyjson_obj_get(root, "st_songs");
    out->station = yyjson_arr_size(chapters) > 0;
    yyjson_val *rows = out->station ? chapters : tracks;
    out->total = (int)yyjson_arr_size(rows);
    int64_t current = yyjson_get_sint(yyjson_obj_get(root, out->station ? "st_cur" : "index"));
    out->current = current >= 0 && current < out->total ? (int)current : -1;
    if (offset < 0) offset = out->current > 0 ? out->current / RADIO_QUEUE_ROWS * RADIO_QUEUE_ROWS : 0;
    int last = out->total ? (out->total - 1) / RADIO_QUEUE_ROWS * RADIO_QUEUE_ROWS : 0;
    out->offset = offset < last ? offset : last;
    int available = out->total - out->offset;
    out->count = available < RADIO_QUEUE_ROWS ? available : RADIO_QUEUE_ROWS;
    for (int row = 0; row < out->count; row++) {
        yyjson_val *item = yyjson_arr_get(rows, (size_t)(out->offset + row));
        copy_text(out->rows[row].title, sizeof out->rows[row].title, get_text(item, "title"));
        copy_text(out->rows[row].artist, sizeof out->rows[row].artist, get_text(item, "artist"));
    }
}

bool radio_status_get(struct radio_status *status, struct radio_queue *page, int offset) {
    yyjson_doc *doc = request_json(
        "GET /api/status HTTP/1.1\r\nHost: 127.0.0.1:9201\r\nConnection: close\r\n\r\n");
    yyjson_val *root = yyjson_doc_get_root(doc);
    yyjson_val *queue = yyjson_obj_get(root, "queue");
    if (!yyjson_is_arr(queue) || !yyjson_is_bool(yyjson_obj_get(root, "paused"))) {
        yyjson_doc_free(doc);
        return false;
    }

    yyjson_val *track = yyjson_arr_get(queue, (size_t)get_number(root, "index", INT_MAX));
    const char *title = get_text(root, "live_title");
    const char *artist = get_text(root, "live_artist");
    if (!*title) {
        title = get_text(root, "title");
        if (!*title) title = get_text(track, "title");
    }
    if (!*artist) artist = get_text(track, "artist");

    *status = (struct radio_status){
        .pos = get_number(root, "tpos", INT_MAX),
        .duration = get_number(root, "tlen", INT_MAX),
        .volume = get_number(root, "volume", RADIO_VOLUME_MAX),
        .spanish = strcmp(get_text(root, "lang"), "es") == 0,
        .paused = yyjson_get_bool(yyjson_obj_get(root, "paused")),
        .stopped = yyjson_get_bool(yyjson_obj_get(root, "stopped")),
        .shuffle = yyjson_get_bool(yyjson_obj_get(root, "shuffle")),
        .has_track = track != NULL,
    };
    copy_text(status->title, sizeof status->title, title);
    copy_text(status->artist, sizeof status->artist, artist);
    copy_text(status->state, sizeof status->state, get_text(root, "state"));
    if (page) read_queue(page, root, queue, offset);
    yyjson_doc_free(doc);
    return true;
}

bool radio_action(const char *action, int value) {
    char body[80], request[320];
    int size = snprintf(body, sizeof body, "{\"action\":\"%s\",\"value\":%d}", action, value);
    if (size < 0 || size >= (int)sizeof body) return false;
    snprintf(request, sizeof request,
             "POST /api/action HTTP/1.1\r\nHost: 127.0.0.1:9201\r\nConnection: close\r\n"
             "X-VI-YTM: 1\r\nContent-Type: application/json\r\nContent-Length: %d\r\n\r\n%s",
             size, body);
    yyjson_doc *doc = request_json(request);
    bool ok = yyjson_get_bool(yyjson_obj_get(yyjson_doc_get_root(doc), "ok"));
    yyjson_doc_free(doc);
    return ok;
}

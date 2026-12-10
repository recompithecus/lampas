/* Read-only companion feed. One real update, not a draw or an ahead step.
   The protocol and the field sources are in docs/aladdin/native/COMPANION.md. */
#include "system/companion.h"
#include "system/launch_options.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef _WIN32
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#include "data/game_tables.h"
#include "data/level_tables.h"
#include "game/beaten.h"
#include "pause/level_screen.h"
#include "pause/menu.h"
#include "player/player.h"
#include "system/task.h"
#include "video/video_internal.h"
#include "video/view.h"

#define CLIENTS 4
#define LINE_BYTES 768

typedef struct {
    int fd;
    size_t start, end; /* tail of a short send: never splice two JSON lines */
    uint64_t dropped;
    char tail[LINE_BYTES];
} Client;

static Client clients[CLIENTS];
static int listener = -1;
static char bound_path[sizeof(((struct sockaddr_un *)0)->sun_path)];
static struct stat bound_stat;

/* Optional developer timing. Do no clock reads in ordinary play. Report the
   first four groups at exit, never print a statistic on an update. */
static int timing;
static unsigned samples, ns[4000];

static uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000u + ts.tv_nsec;
}

static int compare_ns(const void *a, const void *b)
{
    unsigned x = *(const unsigned *)a, y = *(const unsigned *)b;
    return (x > y) - (x < y);
}

static void stop(void)
{
    struct stat current;
    for (int i = 0; i < CLIENTS; i++)
        if (clients[i].fd >= 0) close(clients[i].fd);
    if (listener >= 0) close(listener);
    if (bound_path[0] && !lstat(bound_path, &current) && current.st_dev == bound_stat.st_dev && current.st_ino == bound_stat.st_ino)
        unlink(bound_path);
    for (unsigned i = 0; i + 1000 <= samples; i += 1000) {
        qsort(ns + i, 1000, sizeof *ns, compare_ns);
        fprintf(stderr, "companion: 1000 updates, median %.3f us, max %.3f us\n", ns[i + 500] / 1000., ns[i + 999] / 1000.);
    }
}

static int configure(int fd)
{
    if (fd < 0) return -1;
    if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0 || fcntl(fd, F_SETFD, FD_CLOEXEC) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static int listen_unix(const char *path)
{
    struct sockaddr_un addr = { .sun_family = AF_UNIX };
    if (!*path || strlen(path) >= sizeof addr.sun_path) { errno = ENAMETOOLONG; return -1; }
    strcpy(addr.sun_path, path);
    int fd = configure(socket(AF_UNIX, SOCK_STREAM, 0));
    if (fd < 0) return -1;
    mode_t old = umask(0077);
    int r = bind(fd, (struct sockaddr *)&addr, sizeof addr);
    umask(old);
    if (r || lstat(path, &bound_stat)) {
        close(fd);
        return -1;
    }
    strcpy(bound_path, path);
    return fd;
}

static int loopback(const struct addrinfo *a)
{
    if (a->ai_family == AF_INET)
        return (ntohl(((struct sockaddr_in *)a->ai_addr)->sin_addr.s_addr) >> 24) == 127;
    if (a->ai_family == AF_INET6)
        return IN6_IS_ADDR_LOOPBACK(&((struct sockaddr_in6 *)a->ai_addr)->sin6_addr);
    return 0;
}

static int listen_tcp(const char *endpoint, const char *colon)
{
    char host[256];
    size_t len = (size_t)(colon - endpoint);
    const char *port = colon + 1;
    if (*endpoint == '[' && len >= 2 && colon[-1] == ']') { endpoint++; len -= 2; }
    if (!len || len >= sizeof host || !*port || strlen(port) > 5 || port[strspn(port, "0123456789")] || !atoi(port) || atoi(port) > 65535) {
        errno = EINVAL;
        return -1;
    }
    memcpy(host, endpoint, len);
    host[len] = 0;
    struct addrinfo hints = { .ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM, .ai_flags = AI_NUMERICSERV }, *addresses;
    int e = getaddrinfo(host, port, &hints, &addresses);
    if (e) { fprintf(stderr, "companion: %s: %s\n", host, gai_strerror(e)); errno = EADDRNOTAVAIL; return -1; }
    int fd = -1;
    errno = EACCES;
    for (const struct addrinfo *a = addresses; a; a = a->ai_next) {
        if (!loopback(a)) continue; /* no unauthenticated LAN listener; tunnel to a phone */
        fd = configure(socket(a->ai_family, a->ai_socktype, a->ai_protocol));
        if (fd < 0) continue;
        int yes = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
        if (!bind(fd, a->ai_addr, a->ai_addrlen)) break;
        close(fd);
        fd = -1;
    }
    freeaddrinfo(addresses);
    return fd;
}

static void start(const char *endpoint)
{
    const char *colon = strrchr(endpoint, ':');
    int fd = colon && !strchr(endpoint, '/') ? listen_tcp(endpoint, colon) : listen_unix(endpoint);
    if (fd < 0) { perror("companion: bind (private Unix path or loopback TCP required)"); return; }
    for (int i = 0; i < CLIENTS; i++) clients[i].fd = -1;
    listener = fd;
    if (listen(fd, CLIENTS)) {
        perror("companion: listen");
        stop();
        listener = -1;
        return;
    }
    atexit(stop);
    timing = getenv("ALADDIN_DEV_COMPANION_TIME") != NULL;
}

static void accept_one(void)
{
    int fd = configure(accept(listener, NULL, NULL));
    if (fd < 0) return;
#ifdef SO_NOSIGPIPE
    int yes = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof yes)) { close(fd); return; }
#endif
    for (int i = 0; i < CLIENTS; i++) {
        if (clients[i].fd >= 0) continue;
        clients[i] = (Client){ .fd = fd };
        return;
    }
    close(fd);
}

/* A playable level's caption from the progress table, indexed by the loaded
   level, not the progress (the latter can already point to the next level). */
static const char *caption(unsigned level)
{
    static unsigned last = ~0u;
    static char name[32];
    if (last == level) return name;
    last = level;
    strcpy(name, "null");
    for (unsigned part = 0; part <= 6; part++) {
        for (unsigned stage = 0; stage <= level_select_last_stage(part); stage++) {
            if (progress_level(progress_first(part) + stage) != level) continue;
            const char *title = BeatenTitle(part, stage);
            if (title) snprintf(name, sizeof name, "\"%s LEVEL\"", title);
            else snprintf(name, sizeof name, "\"LEVEL %u.%u\"", part + 1, stage + 1);
            return name;
        }
    }
    return name;
}

static const char *screen_kind(int world, int paused)
{
    if (level_screen_active()) return "level_select";
    if (paused) return "paused";
    switch (g.tasks[0].entry) {
    case TASK_ENTRY_GENIE_SCREEN: return "genie";
    case TASK_ENTRY_ENDING_STAGES: case TASK_ENTRY_ENDING_STORY: return "ending";
    case TASK_ENTRY_CONTINUE_SCREEN: return "continue";
    case TASK_ENTRY_STORY_CARD: return "story";
    }
    if (world) {
        if (g.player_scene || (g.actors[0].resume >= PLAYER_BLOCK(5) && g.actors[0].resume < PLAYER_BLOCK(7))) return "story";
        return "play";
    }
    if (g.level == 0x35) return "story"; /* OpeningStory is called by the boot and title tasks */
    if (video_title_view() || g.tasks[0].entry == TASK_ENTRY_BOOT || g.tasks[0].entry == TASK_ENTRY_TITLE) return "title";
    return "transition";
}

static unsigned decimal(unsigned digits) { return (digits >> 4) * 10 + (digits & 15); }

static int frame(char *out, size_t cap)
{
    const Actor *p = &g.actors[0];
    int world = video_level_view() && g.map_level == g.level && g.level < BEATEN_LEVELS;
    int paused = menu_is_open();
    char player[80] = "null", box[96] = "null", size[48] = "null", hud[128] = "null";
    if (world) {
        int x = (uint16_t)(g.layers[0].scroll_x >> 8) - view.dx, y = (uint16_t)(g.layers[0].scroll_y >> 8) - view.dy;
        if (p->state) snprintf(player, sizeof player, "{\"x\":%d,\"y\":%u,\"facing\":\"%s\"}", view_pos(p->x >> 8), (unsigned)(uint16_t)(p->y >> 8), p->facing ? "left" : "right");
        snprintf(box, sizeof box, "{\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d}", x, y, view.w, view.h);
        snprintf(size, sizeof size, "{\"w\":%u,\"h\":%u}", level_map_layout_columns(g.level, 0) * 256u, level_map_layout_rows(g.level, 0) * 256u);
        snprintf(hud, sizeof hud, "{\"health\":%u,\"lives\":%u,\"apples\":%u,\"gems\":%u,\"continues\":%u}", (unsigned)g.health, (unsigned)g.lives, decimal(g.apples), decimal(g.hud_count_2), (unsigned)g.continues);
    }
    return snprintf(out, cap, "{\"version\":1,\"update\":%" PRIu64 ",\"screen\":\"%s\",\"level_id\":%u,\"level_name\":%s,\"player\":%s,\"view\":%s,\"level_size\":%s,\"hud\":%s,\"pause_menu_open\":%s",
                    nshvc_updates(), screen_kind(world, paused), (unsigned)g.level, world ? caption(g.level) : "null", player, box, size, hud, paused ? "true" : "false");
}

/* Returns bytes consumed; on a terminal error release the slot. */
static size_t write_some(Client *c, const char *p, size_t n)
{
#ifdef MSG_NOSIGNAL
    ssize_t sent = send(c->fd, p, n, MSG_NOSIGNAL);
#else
    ssize_t sent = send(c->fd, p, n, 0); /* SO_NOSIGPIPE */
#endif
    if (sent > 0) return (size_t)sent;
    if (!sent || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
        close(c->fd);
        c->fd = -1;
    }
    return 0;
}

static void publish(Client *c, char *line, size_t n)
{
    if (c->start < c->end) {
        c->start += write_some(c, c->tail + c->start, c->end - c->start);
        if (c->fd < 0) return;
        if (c->start < c->end) { c->dropped++; return; }
    }
    int k = snprintf(line + n, LINE_BYTES - n, ",\"dropped\":%" PRIu64 "}\n", c->dropped);
    if (k < 0 || (size_t)k >= LINE_BYTES - n) { c->dropped++; return; }
    n += (size_t)k;
    size_t sent = write_some(c, line, n);
    if (!sent) c->dropped++;
    else if (sent < n) {
        c->start = 0;
        c->end = n - sent;
        memcpy(c->tail, line + sent, c->end);
    }
}

void companion_update(void)
{
    if (listener < 0) return;
    uint64_t t = timing && samples < 4000 ? now_ns() : 0;
    accept_one();
    char line[LINE_BYTES];
    int n = -1;
    for (int i = 0; i < CLIENTS; i++) {
        if (clients[i].fd < 0) continue;
        if (n < 0) n = frame(line, sizeof line);
        if (n > 0 && (size_t)n < sizeof line) publish(&clients[i], line, (size_t)n);
    }
    if (t && n > 0) ns[samples++] = (unsigned)(now_ns() - t);
}
#else
static void start(const char *endpoint) { (void)endpoint; fprintf(stderr, "companion sockets require a POSIX host\n"); }
void companion_update(void) {}
#endif

static const char *flag_endpoint;

static int set_endpoint(const char *value)
{
    flag_endpoint = value;
    return 1;
}
LAUNCH_OPTION(companion, "--companion-socket", "PATH|HOST:PORT", "Read-only state feed (private Unix path or loopback TCP)", set_endpoint)

void companion_start(void)
{
    const char *endpoint = flag_endpoint ? flag_endpoint : getenv("ALADDIN_COMPANION_SOCKET");
    if (endpoint && *endpoint) start(endpoint);
}

#include "mock.h"
#include <string.h>

#define ARCHIVE(host) "https://" host ".bing.com/HPImageArchive.aspx?format=js&idx=0&n=1&mkt=zh-CN"
#define PHOTO(host) "https://" host ".bing.com/th?id=OHR.Pine_ZH-CN123_640x360.jpg"
#define METADATA(day) "{\"images\":[{\"enddate\":\"" day "\",\"wp\":true,\"urlbase\":\"/th?id=OHR.Pine_ZH-CN123\"}]}"
#define JPEG "\xff\xd8Good\xff\xd9"

static desk_t status(void) {
    desk_t d = {.options = sim.cfg.ui};
    network_status(&d);
    return d;
}
static void wallpaper(int elapsed_ms, const reply_t *replies) {
    sim.replies = replies; /* NULL forbids HTTP entirely for this step. */
    advance(WALLPAPER, elapsed_ms);
    assert(!sim.replies || !sim.replies->url);
    assert(!status().downloading);
}
static void got_ip(void) {
    sim.link = sim.lease = true;
    sim.handlers[IP_EVENT_STA_GOT_IP](NULL, IP_EVENT, IP_EVENT_STA_GOT_IP, NULL);
    advance(STATION, 0);
    assert(status().online && status().syncing);
}

static void connect_and_sync(void) {
    sim.cfg.ui.scene = BING;
    strcpy(sim.cfg.ssid, "example");
    sim.cached_date = 20240101;
    network_set(&sim.cfg);
    network_request(false, true); /* Retain the force request until we have time and IP. */
    wallpaper(0, NULL);

    sim.fail_start = true;
    advance(STATION, 0);
    assert(!network_ready() && !sim.connects);
    sim.fail_start = false;
    advance(STATION, 5000);
    assert(sim.connects == 1);
    sim.link = true;
    advance(STATION, 30000); /* Associated but no DHCP lease. */
    assert(sim.disconnects == 1 && !network_ready());
    advance(STATION, 5000);
    assert(sim.connects == 2);
    got_ip();
    wallpaper(0, NULL);
    assert(!status().today && !status().ntp && sim.syncs == 1);

    sim.epoch = 1704067200; /* Jan 1 2024, 08:00 in China. */
    sim.on_sync(&(struct timeval){.tv_sec = sim.epoch});
    advance(STATION, 0);
    assert(status().ntp && !status().syncing && status().today);

    /* lwIP owns the hourly poll. The UI must not restart SNTP or spin forever. */
    advance(STATION, 3599999);
    assert(sim.interval == 3600000 && !status().syncing);
    advance(STATION, 1);
    assert(status().syncing && sim.syncs == 1);
    advance(STATION, 30000);
    assert(!status().syncing && status().ntp);
    network_request(true, false);
    assert(sim.syncs == 1); /* The UI only submits the command. */
    advance(STATION, 0);
    assert(sim.syncs == 2 && status().syncing);
}

static void cross_midnight(void) { sim.epoch += 16 * 3600; }
static void disable_updates(void) { sim.cfg.ui.scene = 0; }
static void daily_updates(void) {
    const reply_t alternate[] = {
        {ARCHIVE("www"), METADATA("20231231")}, {ARCHIVE("cn"), METADATA("20240101")},
        {PHOTO("cn"), "\xff\xd8Unsupported\xff\xd9"}, {PHOTO("www"), JPEG}, {0},
    };
    wallpaper(0, alternate); /* The offline request must bypass today's cache. */
    wallpaper(2000, NULL);
    assert(sim.writes == 1 && !status().download_failed);

    network_request(false, true);
    wallpaper(0, (reply_t[]){{ARCHIVE("www"), NULL}, {ARCHIVE("cn"), "<html>error</html>"}, {0}});
    assert(status().download_failed && status().today && sim.writes == 1);
    wallpaper(899999, NULL);
    wallpaper(1, alternate);
    assert(!status().download_failed && sim.writes == 2);

    network_request(false, true);
    sim.during_decode = cross_midnight;
    wallpaper(0, alternate);
    assert(!status().today && sim.writes == 2); /* Never publish yesterday's download. */
    sim.during_decode = NULL;
    const reply_t today[] = {{ARCHIVE("www"), METADATA("20240102")}, {PHOTO("www"), JPEG}, {0}};
    wallpaper(2000, today);
    assert(status().today && sim.cached_date == 20240102 && sim.writes == 3);
    network_request(false, true);
    sim.during_decode = disable_updates;
    wallpaper(0, today);
    sim.epoch += 86400;
    wallpaper(2000, NULL);
    assert(sim.writes == 3);
}

static void reconnect(void) {
    sim.lease = false; /* DHCP can expire well before the lost-IP callback. */
    advance(STATION, 1000);
    assert(!status().online && !status().syncing);
    advance(STATION, 5000);
    got_ip();
    assert(sim.connects == 3 && sim.syncs == 3);
    sim.link = false; /* Stale IP still present. */
    sim.handlers[WIFI_EVENT_STA_DISCONNECTED](NULL, WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, NULL);
    advance(STATION, 0);
    assert(!status().online);
    advance(STATION, 4999);
    assert(sim.connects == 3);
    advance(STATION, 1);
    got_ip();
    assert(sim.connects == 4 && sim.syncs == 4);

    sim.cfg.ssid[0] = 0;
    network_set(&sim.cfg);
    advance(STATION, 0);
    advance(STATION, 60000);
    assert(!network_ready() && sim.connects == 4);
}

int main(void) {
    network_start();
    assert(network_initialized());
    connect_and_sync();
    daily_updates();
    reconnect();
    shutdown_workers();
}

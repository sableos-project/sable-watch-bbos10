/*
 * Sable Watch engine C API.
 *
 * This is the only header the BlackBerry 10 app includes. It is plain C so
 * the app (Qt 4.8, NDK GCC 4.6) can link an engine built with GCC 9: no C++
 * types and no exceptions cross this boundary.
 *
 * Threading: every call locks the engine. Callbacks run on the calling
 * thread after the lock is released, so a callback may call the engine again.
 *
 * The wire format is described in docs/protocol.md.
 */
#ifndef SABLE_ENGINE_H
#define SABLE_ENGINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Service UUIDs and ports shared with the watch app (SableProtocol.kt) */
#define SABLE_BLE_SERVICE_UUID "7a8b0001-5e4d-4c3b-9a8f-1e2d3c4b5a69"
#define SABLE_BLE_CHAR_TX_TO_WATCH "7a8b0002-5e4d-4c3b-9a8f-1e2d3c4b5a69"
#define SABLE_BLE_CHAR_RX_FROM_WATCH "7a8b0003-5e4d-4c3b-9a8f-1e2d3c4b5a69"
#define SABLE_SPP_SERVICE_UUID "7a8b0010-5e4d-4c3b-9a8f-1e2d3c4b5a69"
#define SABLE_TCP_SYNC_PORT 47892
#define SABLE_UDP_DISCOVERY_PORT 47893

typedef enum {
  SABLE_MSG_PING = 0x01,
  SABLE_MSG_NOTIFICATION = 0x02,  /* BB10 Hub -> Watch */
  SABLE_MSG_NOTIF_ACTION = 0x03,  /* Watch quick-reply / dismiss -> BB10 */
  SABLE_MSG_MEDIA_CONTROL = 0x04, /* Watch play/pause/next/prev/vol -> BB10 */
  SABLE_MSG_HEALTH_BATCH = 0x05,  /* Watch steps/HR/sleep JSON -> BB10 */
  SABLE_MSG_WATCH_CONFIG = 0x06,  /* BB10 World Clock / Agenda Peek -> Watch */
  SABLE_MSG_WIFI_HANDOFF = 0x07   /* BB10 LAN/Hotspot IP:Port -> Watch over Bluetooth */
} sable_msg_type_t;

typedef enum {
  SABLE_TRANSPORT_NONE = 0,
  SABLE_TRANSPORT_BLE = 1,
  SABLE_TRANSPORT_WIFI = 2,
  SABLE_TRANSPORT_SPP = 3 /* Bluetooth Classic (RFCOMM) */
} sable_transport_t;

/* What the watch reported last. -1: not reported. */
typedef struct {
  int64_t timestamp_sec;  /* 0: nothing received yet */
  int32_t heart_rate_bpm; /* the last one measured today, or 0 */
  int64_t heart_rate_sec;
  int32_t watch_battery_pct;
  int32_t watch_charging; /* 1, 0 or -1 */
} sable_health_latest_t;

/* One local calendar day. Totals the watch did not report are -1. */
typedef struct {
  int64_t start_sec; /* local midnight */
  bool has_data;
  int32_t steps;
  int32_t distance_m;
  int32_t calories_kcal;
  int32_t floors;
  int32_t hr_min; /* 0 in all three: no heart rate that day */
  int32_t hr_avg;
  int32_t hr_max;
} sable_day_t;

typedef struct sable_engine sable_engine_t;

/* Callback fired when a complete packet is decoded on any transport */
typedef void (*sable_packet_cb)(sable_msg_type_t type, const uint8_t* payload, uint32_t payload_len,
                                sable_transport_t via, void* user_data);

/* Callback fired when engine wants to transmit raw bytes. BLE data is already
   split into MTU-sized chunks; Wi-Fi and SPP get whole frames. */
typedef void (*sable_tx_cb)(sable_transport_t via, const uint8_t* data, uint32_t len, void* user_data);

#pragma GCC visibility push(default)

/* Lifecycle */
sable_engine_t* sable_engine_create(const char* sqlite_db_path);
void sable_engine_destroy(sable_engine_t* engine);

void sable_engine_set_callbacks(sable_engine_t* engine, sable_packet_cb on_packet, sable_tx_cb on_tx, void* user_data);

/* Connection state updates from the app's TransportManager */
void sable_engine_set_ble_state(sable_engine_t* engine, bool connected, uint16_t att_mtu);
void sable_engine_set_spp_state(sable_engine_t* engine, bool connected);
void sable_engine_set_wifi_state(sable_engine_t* engine, bool tcp_client_connected, const char* local_ip);

/* Feed raw incoming bytes from any transport; frames may be split or joined */
void sable_engine_feed_rx(sable_engine_t* engine, sable_transport_t via, const uint8_t* data, size_t len);

/* High-level outbound commands over the best link: Wi-Fi, then SPP, then BLE.
   They return false if no link is up. */
bool sable_engine_send_notification(sable_engine_t* engine, const char* app_id, const char* title, const char* body,
                                    int64_t timestamp_sec);

bool sable_engine_send_watch_config(sable_engine_t* engine, const char* city1, const char* tz1, const char* city2,
                                    const char* tz2, const char* city3, const char* tz3, const char* next_event_title,
                                    int64_t next_event_start_sec);

/* Tells the watch, over Bluetooth, where the TCP server is */
bool sable_engine_trigger_wifi_handoff(sable_engine_t* engine);

/* Wi-Fi discovery. If the datagram is a discovery probe (a PING frame) writes
   the reply (a WIFI_HANDOFF frame) to out and returns its length; otherwise,
   or if out is too small, returns 0. Needs no engine instance. */
uint32_t sable_discovery_reply(const uint8_t* datagram, size_t datagram_len, const char* local_ip, uint8_t* out,
                               uint32_t out_size);

/* Health Store Queries (for Cascades UI charts & Active Frame) */
bool sable_engine_get_latest(sable_engine_t* engine, sable_health_latest_t* out_latest);

/* Fills out_days with the last count days, oldest first, ending today */
bool sable_engine_get_days(sable_engine_t* engine, sable_day_t* out_days, int count);

/* Returns newly allocated JSON array string of recent samples; caller must call sable_free_string() */
char* sable_engine_export_health_json(sable_engine_t* engine, int limit);
void sable_free_string(char* str);

/* Notification per-app filter rules (Gadgetbridge-style) */
bool sable_engine_set_app_filter(sable_engine_t* engine, const char* app_id, bool enabled);
bool sable_engine_is_app_allowed(sable_engine_t* engine, const char* app_id);
#pragma GCC visibility pop

#ifdef __cplusplus
}
#endif

#endif /* SABLE_ENGINE_H */

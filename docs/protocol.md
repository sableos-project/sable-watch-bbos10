# Protocol

The phone (`engine/src/protocol.cpp`) and the watch
(`watch/.../protocol/SableProtocol.kt`) speak the same frames on every link.
Both are tested against [`test/vectors/frames.txt`](../test/vectors/frames.txt).
Change the three together.

## Frame

All numbers are big-endian.

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 2 | Magic, `0x5342` ("SB") |
| 2 | 1 | Type |
| 3 | 4 | Payload length, at most 1 MiB |
| 7 | 4 | CRC-32 of the payload |
| 11 | n | Payload, UTF-8 JSON |

A receiver skips bytes until it finds the magic, drops frames with a wrong
checksum and ignores types it does not know. The checksum finds damage, not
tampering.

| Type | Name | Direction | Payload |
| --- | --- | --- | --- |
| 1 | PING | both | Empty. The watch answers with another PING. |
| 2 | NOTIFICATION | to watch | `{"app","title","body","ts"}` |
| 3 | NOTIF_ACTION | to phone | `{"action":"reply","app","title","text"}` |
| 4 | MEDIA_CONTROL | to phone | Contains `play`, `pause`, `next` or `prev` |
| 5 | HEALTH_BATCH | to phone | `[{"ts","steps","hr","sleep","bat","dist","cal","floors","chg"}]` |
| 6 | WATCH_CONFIG | to watch | World clocks and the next calendar event |
| 7 | WIFI_HANDOFF | to watch | `{"ip","port"}` |

`ts` is in Unix seconds, `sleep` in minutes and `bat` in percent. `steps`,
`dist` (metres), `cal` (kilocalories) and `floors` are totals since midnight on
the watch. `chg` is 1 while the watch charges, otherwise 0.

The watch sends the totals as one entry, and heart rates as entries with only
`ts` (when it was measured) and `hr`, one a minute at most. 1.0.0 and older put
`hr` in the entry with the totals, 0 if there was none. `dist`, `cal`,
`floors` and `chg` were added in 1.0.0. They are left out when the watch does
not know them, and either side may be older than the other.

## Links

| Link | Server | Details |
| --- | --- | --- |
| Bluetooth Classic | Watch | RFCOMM, service `7a8b0010-5e4d-4c3b-9a8f-1e2d3c4b5a69`; paired devices only |
| Bluetooth LE | Watch | GATT service `7a8b0001-...`, in the advert itself. The phone writes to one characteristic and subscribes to the other. A frame is cut into chunks of MTU - 3 bytes. |
| Wi-Fi | Phone | TCP 47892 |

To find the phone on Wi-Fi, the watch broadcasts a PING frame to UDP 47893.
The phone answers the sender with a WIFI_HANDOFF frame. The watch connects to
the address the answer came from.

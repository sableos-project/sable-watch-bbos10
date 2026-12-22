# Architecture

```
 BlackBerry 10                                      Wear OS
+---------------------------------------+          +---------------------------+
| SableWatch.so      SableWatchService  |  RFCOMM  | SableBridgeService        |
| app/src/ui   UDP   app/src/service    | <------> |   ClassicLink             |
|   QML     <------>   SppLink          |  GATT    |   BleLink                 |
|     |     loopback   BleLink          | <------> |   WifiLink                |
|     |                TCP, discovery   |  TCP     |                           |
|     |                    |            | <------> | HealthCollector           |
|     +--- sable_engine ---+            |          | HubNotifications          |
|          (C API, SQLite)              |          | MainActivity              |
+---------------------------------------+          +---------------------------+
```

## Phone

**Two processes.** The headless service owns every connection, so they
survive when the app is closed. The app starts the service, asks it for its
status every three seconds and starts it again if it falls silent. The message
grammar is in `app/src/ipc.hpp`. Both open the same SQLite file, which the
engine keeps in the app's private data folder.

**The engine is a separate library with a C API.** The NDK's compiler is from
2012. The engine is C++17, built with GCC 9.3, and carries its own C++ runtime
and SQLite with all symbols hidden. Only plain C crosses the boundary. The
engine does no I/O of its own except SQLite: the service hands it received
bytes and it calls back with bytes to send, after releasing its lock.

**`_sys_headless_nostop`.** A BB10 headless app is stopped shortly after it
starts unless it holds this permission.

**Threads.** Bluetooth callbacks arrive on the system library's own threads,
which must not touch Qt objects. They only queue a call to the Qt thread.
Opening an RFCOMM connection blocks, so `SppLink` has a thread.

## Links

The engine sends on the best link that is up: Wi-Fi, then Bluetooth Classic,
then Bluetooth LE.

- **Bluetooth Classic** is the main link: fast enough, reconnects by itself,
  and only paired devices can use it. The phone dials; the watch listens.
- **Bluetooth LE** is the fallback without pairing. Wear OS advertises under a
  random address that changes, so the phone has to scan for the service UUID
  each time. A saved address does not work. The scan stops while Bluetooth
  Classic is up.
- **Wi-Fi** is for when Bluetooth fails, or on request, since it uses the most
  battery. The watch binds its sockets to the Wi-Fi network. Otherwise Wear OS
  sends them through the paired Android phone
  ([Android documentation](https://developer.android.com/training/wearables/data-layer/network-access)).

## Watch

`SableBridgeService` is a foreground service of type `connectedDevice`, plus
`health` when activity recognition is allowed. It publishes `BridgeStatus`,
which the screen shows. Link callbacks are moved to the main thread before
anything else happens.

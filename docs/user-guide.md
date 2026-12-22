# User guide

## Connect for the first time

Install the same version on both devices, then:

1. On the watch, open **Sable Watch** and allow Bluetooth. Allow the sensors
   too if you want steps and heart rate.
2. Tap **Make discoverable** on the watch.
3. On the BlackBerry, open Settings > Networks and Connections > Bluetooth and
   pair the watch. Confirm the code on both.
4. Open **Sable Watch** on the BlackBerry. It finds the paired watch by its
   name. If you have several watches, enter the address of the right one under
   **Setup** and tap **Connect**.

The watch keeps its connection to your Android phone.

If the watch does not appear or refuses to pair, use Bluetooth LE or Wi-Fi.
Bluetooth LE needs no pairing: leave both apps open and close together.

## Connect over Wi-Fi

1. Join both devices to the same Wi-Fi network, or join the watch to the
   BlackBerry's hotspot.
2. Open Sable Watch on the BlackBerry.
3. Tap **Connect over Wi-Fi** on the watch.

Guest and office networks often stop devices from seeing each other. Read
[SECURITY.md](../SECURITY.md) before you use a network you do not control.

## If it does not connect

Both apps show each link and the last thing that happened to it.

| You see | It means |
| --- | --- |
| Phone: Sync service, Not running | The headless service did not start. Reinstall the app and restart the phone. If the row flips on and off, the system keeps stopping the service: please report it. |
| Phone: Bluetooth stays Not connected | The watch is not paired, its name does not contain "watch" (enter its address), or its app is not running. |
| Watch: Bluetooth LE, Cannot advertise | Restart Bluetooth on the watch. |
| Watch: No Wi-Fi | The watch has no saved network in range. Add one in its Wi-Fi settings. |
| Watch: BlackBerry not found on this Wi-Fi | They are on different networks, or the network blocks devices from each other. |

The logs say more. On the BlackBerry, in Documents:

- `sable-watch-service-log.txt`: every connection attempt and its error code.
- `sable-watch-ui-log.txt`: starting the service.

On the watch: `adb logcat -s SableBridge SableClassic SableBle SableWifi`.

Both contain device addresses; remove them before posting a log in public.

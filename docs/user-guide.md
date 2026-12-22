# User guide

## Connect for the first time

Install the newest build on both devices, then:

1. On the watch, open **Sable Watch** and allow Bluetooth. Allow the sensors
   too if you want steps and heart rate.
2. Tap **Make discoverable** on the watch.
3. Open **Sable Watch** on the BlackBerry, go to the **Watch** tab and tap
   **Connect**. It searches for the watch by its name and pairs it. If you have
   several watches, enter the address of the right one first.
4. Confirm the code on both devices.

The watch keeps its connection to your Android phone.

<table>
<tr>
  <td align="center"><img src="screenshots/watch.png" width="180" alt="The Watch tab"><br><sub>The Watch tab</sub></td>
  <td align="center"><img src="screenshots/active-frame.png" width="180" alt="Minimised on the home screen"><br><sub>Minimised on the home screen</sub></td>
</tr>
</table>

If the watch does not appear or refuses to pair, use Bluetooth LE or Wi-Fi.
Bluetooth LE needs no pairing: leave both apps open and close together.

## Connect over Wi-Fi

1. Join both devices to the same Wi-Fi network, or join the watch to the
   BlackBerry's hotspot.
2. Open Sable Watch on the BlackBerry.
3. Tap **Connect over Wi-Fi** on the watch.

Guest and office networks often stop devices from seeing each other. Read
[SECURITY.md](../SECURITY.md) before you use a network you do not control.

## Today and Trends

**Today** shows the totals since midnight, and yesterday's for comparison. The
heart rate is the last one the watch measured. **Trends** shows a bar for each
day; a day without a bar has no readings.

<table>
<tr>
  <td align="center"><img src="screenshots/today.png" width="180" alt="Today"><br><sub>Today</sub></td>
  <td align="center"><img src="screenshots/trends-7-days.png" width="180" alt="Trends, 7 days"><br><sub>Trends, 7 days</sub></td>
  <td align="center"><img src="screenshots/trends-30-days.png" width="180" alt="Trends, 30 days"><br><sub>Trends, 30 days</sub></td>
  <td align="center"><img src="screenshots/settings.png" width="180" alt="Settings"><br><sub>Settings</sub></td>
</tr>
</table>

- The phone only knows what the watch sent while they were connected. Today's
  totals catch up at the next connection, and so do the heart rates of the
  last 24 hours. Restarting the watch loses those not sent yet.
- The watch decides how often it measures. For more heart rates, choose
  continuous measuring in the watch's own health settings.
- `--` means that the watch did not report the figure. For all of them, allow
  the sensors in the watch app.
- Calories include what the body uses at rest.

Set the step goal in **Settings**. Distance is in kilometres or miles as set
on the phone, unless you choose one there.

## If it does not connect

Both apps show each link and the last thing that happened to it.

| You see | It means |
| --- | --- |
| Phone: Sync service, Not running | The headless service did not start. Reinstall the app and restart the phone. If the row flips on and off, the system keeps stopping the service: please report it. |
| Phone: Bluetooth stays Not connected | The watch is not paired (tap **Connect** on the **Watch** tab), its name does not contain "watch" (enter its address), or its app is not running. |
| Watch: Bluetooth LE, Cannot advertise | Restart Bluetooth on the watch. |
| Watch: No Wi-Fi | The watch has no saved network in range. Add one in its Wi-Fi settings. |
| Watch: BlackBerry not found on this Wi-Fi | They are on different networks, or the network blocks devices from each other. |

The logs say more. On the BlackBerry, in Documents:

- `sable-watch-service-log.txt`: every connection attempt and its error code.
- `sable-watch-ui-log.txt`: starting the service.

On the watch: `adb logcat -s SableBridge SableClassic SableBle SableWifi`.

Both contain device addresses; remove them before posting a log in public.

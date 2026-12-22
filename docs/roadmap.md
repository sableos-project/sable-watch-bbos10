# Roadmap

## Prove on hardware first

Done: a Galaxy Watch 7 pairs with a Leap, and alerts arrive over Bluetooth
Classic and over Wi-Fi (0.2.1), while the watch stays connected to its Android
phone. The 1.0.0 screens work on a Leap.

These cannot be tested without both devices. Each could change the design:

1. The Bluetooth link comes back by itself after the watch was out of range.
2. BB10 connects to the random address a watch advertises. If it refuses,
   Bluetooth LE is out and Wi-Fi is the only link without pairing. Bluetooth
   LE is not tried while Bluetooth Classic is connected.
3. The service keeps running for a day in an AUTHOR-signed package, with the
   phone locked.
4. Battery cost on both devices over a normal day.

5. The Today and Trends screens on phones with other screens than the Leap's
   (Q5, Q10, Passport).

## Next

- **Authenticated Wi-Fi.** Exchange a key over Bluetooth Classic and use it on
  Wi-Fi. Needed before any real message goes over the network.
- **Hub alerts.** Read new messages through the BlackBerry message API and
  send them as NOTIFICATION frames. Nothing reads the Hub today.
- **Quick replies.** The watch sends them; the phone only logs that one came.
- **World clocks and the next event on the watch**, as a tile. The phone
  already sends them.
- **Media buttons on the watch.** The phone already obeys them.

## Later

- Sleep, which needs Samsung or Health Connect data rather than passive
  monitoring.
- Resend what was lost while disconnected. Health totals recover by
  themselves; heart rates and alerts do not.

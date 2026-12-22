# Roadmap

## Prove on hardware first

These cannot be tested without a Leap and a Galaxy Watch. Each could change
the design:

1. The Galaxy Watch pairs with the Leap while it stays paired with an Android
   phone. If it refuses, Bluetooth Classic is out.
2. BB10 connects to the random address a watch advertises. If it refuses,
   Bluetooth LE is out and Wi-Fi is the only link without pairing.
3. The service keeps running for a day in an AUTHOR-signed package, with the
   phone locked.
4. Battery cost on both devices over a normal day.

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
  themselves; alerts do not.

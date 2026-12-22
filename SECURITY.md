# Security policy

Sable Watch moves personal data (alerts, the next calendar event, steps and
heart rate) between a watch and a BlackBerry 10 phone. Nothing is sent to a
server.

## Known limits

- **Wi-Fi is not encrypted or authenticated.** While the phone's service runs,
  any device on the same network can connect to TCP port 47892, receive what
  is sent to the watch and send false data. Use it on networks you trust. It
  must be fixed before real Hub messages are added; see
  [docs/roadmap.md](docs/roadmap.md).
- **Bluetooth LE is not authenticated either.** Anyone in range can connect to
  the watch. Bluetooth Classic accepts only paired devices.
- The app and its service talk over UDP on the phone itself (ports 47894 and
  47895). Other apps on the phone could send the same commands.
- The logs in `shared/documents` hold Bluetooth and network addresses, but no
  message text. Redact them before sharing them publicly.

Frames from the network are untrusted input: the engine and the watch limit
their size and check them, and CI tests the engine with AddressSanitizer and
UndefinedBehaviorSanitizer. CodeQL scans the engine and the watch app.

## Signing

Release packages are signed only on the maintainer's machine; see
[docs/RELEASE_SIGNING.md](docs/RELEASE_SIGNING.md). No signing material is ever
supplied to CI. Check downloads against the release's `SHA256SUMS.txt`.

BB10 is no longer supported by BlackBerry and receives no OS security updates.
Installing a `-devMode` package or rooting a device lowers its protections;
do so only on a device you dedicate to that use.

## Report a vulnerability privately

Use the repository's [security advisories page](https://github.com/sableos-project/sable-watch-bbos10/security/advisories)
if private vulnerability reporting is enabled. Otherwise contact a maintainer
privately through a verified channel. Do not open a public issue with exploit
details or secrets. No response-time SLA is promised.

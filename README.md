# Pulse Link · ESP32-S3 firmware

Use a Neural Band as a mouse, or preview handwriting on glasses and send it to a focused text field. A Glassly miniapp on the phone reads the gestures. A Seeed Studio XIAO ESP32-S3 turns them into standard mouse and keyboard reports. **The band does not pair directly with the board.**

> **Community test release.** Pulse 2.1.1 was submitted to the Glassly Miniapp Store for review. Submission does not mean approval or availability. This repository contains the receiver firmware, hardware and offline QR viewer, not the miniapp. New QR enrollment and both output paths still need physical testing. Do not replace a working installation to test this build.

The simplest output path is **Mac over a USB-C data cable**. It needs no prior Bluetooth bond. The phone still needs a local Wi-Fi path to the board. Bluetooth output to iPhone requires an existing phone bond; wireless Mac and Apple TV are experimental.

This is a source reconstruction for new local builds, not a firmware dump or a byte-for-byte reproduction. It uses a fresh identity for each board and no bundled SDKs, board libraries, binaries or device history. The [hardware notes](hardware/README.md) cover the enclosure and paddle. **P3 is a fit prototype, not a validated design.** The board’s BOOT button serves as the paddle without an enclosure.

## How it works

```text
Neural Band → Glassly on the phone ── local Wi-Fi ──→ XIAO ESP32-S3
                  ↕                                      ├─ USB HID → attached computer
            Glasses preview                              └─ BLE HID → selected bonded host
```

1. **Pointer first.** The companion accumulates small wrist movements and preserves pinch edges. `MouseBridge/Report.h`, `Travel.h` and `UsbMotion.h` reject stale movement, adjust travel and split larger USB moves.
2. **Then deliberate writing.** Glassly recognizes text, not the board. The companion waits for a presented preview before accepting confirmation. `InkControl.h` checks the live route again before sending each keystroke. No Enter is appended.
3. **One destination at a time.** `Route.h` tracks selection separately from readiness. The firmware tries to release the old host before changing routes and invalidates queued input on changes. `Radio.h` checks identity, encryption, authentication, bonding and report subscriptions. A disconnected host cannot be guaranteed to receive a release.
4. **Power and portability.** Long-press sleep waits for paddle release before enabling wake. `Link.h` and `Policy.h` let the phone connect directly when a shared network is unavailable, without bridging that network to the hotspot.

The miniapp connects to `ws://bandmouse.local/mouse-v2`. Signed challenge responses use HMAC-SHA256. Drafts use AES-GCM; movement and control traffic is authenticated but **not confidential**. Use a trusted network and USB host. Neither Wi-Fi authentication nor a matched sender verifies the focused application.

## Build locally

Use a trusted Mac, the plain XIAO ESP32-S3, a USB-C **data** cable and a phone running a compatible Glassly version with Neural Band Air Mouse enabled. For writing, enable handwriting and use a glasses display that can acknowledge the preview. Grant Glassly Local Network access. No cloud relay is part of this bridge.

### 1. Check the source without any secrets

Install Python 3.9+ and a C++17 compiler. From the repository root:

```sh
sh test.sh
```

This runs native control-loop tests and simulated Wi-Fi and reconnect cases. It does not contact a board. Tests cover stale input, route switching, text confirmation, sleep, timing wraparound and network role changes. They cannot prove real host compatibility, radio timing, enclosure fit or battery performance.

### 2. Create a private identity per board and compile

Install Arduino CLI 1.6.1 and the Espressif `esp32:esp32` core 4.0.0 using the Espressif board index. Check `arduino-cli core list`. With a custom Arduino data directory, set `ARDUINO_DIRECTORIES_DATA` to the directory containing `packages/`; otherwise the builder uses the standard macOS Arduino15 directory.

```sh
umask 077
python3 provision.py --create    # once; refuses to overwrite even a partial setup
python3 provision.py             # check the existing files without printing them
python3 local_build.py           # compile only; no flash or upload
```

The local identity lives **outside this checkout** in `~/.pulse-link-local/`. `pair` is a random shared sender/firmware secret. `hotspot` is an independent random password for the access point. Keep them together in private storage. Read `hotspot` only in a private local viewer when joining Pulse-Link. Never use `pair` as the Wi-Fi password. Use a separate private user environment per board; the helper supports one identity per home directory. Rebuilding with the same credentials retains that identity. **Neither the hotspot password nor a Bluetooth PIN pairs the app.** The companion needs a separate secure enrollment step for this device’s signing secret. See the private QR instructions below. Never post the secret, put it in a public app, or send it for review.

Each build creates an owner-only directory under that same location. It prints the directory name, not the credentials. Firmware targets `esp32:esp32:XIAO_ESP32S3:USBMode=default` (TinyUSB). The builder verifies stock library hashes and modifies **only a temporary build copy** of BLE for deferred PIN entry, bond preservation and reconnect diagnostics. Do not compile the bare sketch or bypass a revision mismatch.

| Private output inside the build directory | Purpose |
| --- | --- |
| `out/MouseBridge.ino.bin` | Application image with the matching secret and hotspot password |
| `private.log`, intermediate sources and caches | Local diagnosis only; treat all as sensitive |

**Never publish those outputs**, a keyed checkout, a flash readback or serial logs. Keep build folders off shared drives. The firmware embeds credentials; access to them can grant control of a host. Dependencies are obtained separately under their own terms. The public source does not grant redistribution rights to Glassly packages or third-party tools.

### 3. Before any installation

No command above installs, uploads, resets or erases a device. Wait for the matching companion before attempting an end-to-end test. For the board, first confirm its exact model, flash layout and recovery method. A blank board needs a matching bootloader and partition layout as well as the application. Use the board toolchain's verified layout, **not guessed offsets**. On an existing board, preserve NVS, bonds, bootloader and partitions; back up privately, verify compatibility, then use an application-only procedure. Stop if you cannot distinguish these cases. Do not erase all to solve pairing issues.

## Operation with a matched companion

### Private QR enrollment for Pulse 2.1.1

Use a separate test receiver and a unique build identity. On the trusted computer that built the firmware, use a private screen with no recording, mirroring or screen sharing. With Python 3 and Tk installed, run from the repository root:

```sh
python3 -m venv ~/.pulse-link-local/qr-env
~/.pulse-link-local/qr-env/bin/python -m pip install 'qrcode==8.2'
~/.pulse-link-local/qr-env/bin/python pairing_qr.py
```

The offline viewer displays a **reusable credential** for 60 seconds. Escape closes it; closing does not revoke the key. Never post the QR in Discord or send it to anyone. If exposed, replace the receiver credential by rebuilding and reinstalling with a new identity.

Join the same trusted Wi-Fi or the receiver’s Pulse-Link network first. In Pulse, choose **Scan pairing QR**, scan the private display, wait for receiver verification, then tap **Connect**. This is not Bluetooth pairing. Disconnect stops the current session; Forget removes the saved credential from the app, not other copies. Check the destination before testing in a blank note. Report issues to the developer in the Glassly Discord without logs or credentials.

### Operation

1. Power the board from the intended computer. Start in **Glasses** mode, the fresh default. A previous selection can persist across reset or wake.
2. If the board already has saved Wi-Fi credentials, put the phone on that same trusted network. Otherwise wait about 15 seconds, join **Pulse-Link** with the private `hotspot` password, and stay connected despite the no-internet warning. Open the enrolled miniapp, tap Connect and look for **Online**.
3. Release all pinches. Double-tap **BOOT**, not RESET, with less than 330 ms between taps. The cycle is **Glasses → Mac → iPhone → Glasses**. Wait for the selected host to become ready. Mac means *the attached USB host*, not verified macOS.
4. Rotate your wrist in a safe area, then test an index pinch in a scratch document. The phone's movement test sends real motion; do not use it while in TV mode. Return to Glasses before unplugging or changing hosts.

### Network behavior

The board first tries the saved station network. It switches to a single-client WPA2 access point after roughly **15 seconds without a usable station** or **60 seconds without an authenticated controller**. It retries station mode after **three minutes with no associated station or authenticated controller**. Disconnect the phone from the hotspot to let it retry. The modes are exclusive; Pulse-Link does not supply internet. This firmware does not accept new router credentials over serial. A fresh board can use the hotspot without provisioning a router.

### Controls

| Action | Result |
| --- | --- |
| Index pinch in mouse mode | Click; keep pinched to drag. Release before changing targets. |
| Middle pinch for about one second, then release | Start writing, or discard the current draft. |
| Brief middle pinch while writing | Remove the last character locally. |
| Review the latest preview, wait half a second, then hold a new index pinch 0.5–1.5 seconds and release | Type the approved draft. A short tap does not approve it. |
| Single BOOT tap | Open writing or confirm a settled preview; also exits pause or scroll. |
| Hold BOOT about one second, then release | Pause mouse input or cancel writing. |
| Tap BOOT, then hold the second press about one second on USB Mac | Enter vertical scrolling. Tap to exit. |
| Hold BOOT for three seconds, release fully | Deep sleep. Tap once to wake. Do not hold BOOT through reset. |

Writing accepts **1–64 printable US-layout ASCII characters**. Avoid other keyboards during preview. Check the whole display and focused field before approving. A stale preview can require a refresh and another confirmation. A disconnect can leave a partial word; inspect the field before retrying.

## Optional Bluetooth hosts

**Fresh-board limitation:** this revision has no first-phone pairing wizard. If no role records exist and there is exactly one existing bond, firmware treats it as the phone. Only use that migration path if you know the bond belongs to the intended phone. A blank board can still use USB Mac. Do not copy bond stores or clear pairings to force enrollment.

For local status, close other serial monitors, identify the correct board with `arduino-cli board list`, then set `BAND_PORT` to that board's verified macOS serial port. For example, replace the placeholder before running:

```sh
export BAND_PORT='/dev/cu.usbmodemYOUR_PORT'
python3 status.py
```

- **iPhone BLE:** select iPhone with a double-tap. A single authenticated, bonded and subscribed phone is required. Keyboard and mouse subscriptions are separate.
- **Experimental wireless Mac:** only with `enrolled=1` and an unused Mac slot, run `python3 pair.py mac` in a private Terminal. Confirm the intended host, choose **Band Mouse** on it and type its six digits into the hidden prompt. Wait for `Bound`. With Mac selected, USB takes priority. On power without an enumerated USB host, the firmware tries the saved Mac BLE role. Reconnection is not guaranteed. The legacy card still says **Mac USB**; USB scroll and smoothing do not transfer to BLE.
- **Experimental Apple TV:** use `python3 pair.py tv` with the same prerequisites. From iPhone selection tap BOOT, then hold the next press about one second. Three short repeated LED flashes indicate TV mode. Motion sends arrows, index pinch sends Return and a BOOT tap sends Escape. The legacy card still says **iPhone BLE**. Use the home screen, never a purchase prompt. Double-tap to exit. TV is temporary.

Pairing closes after 90 seconds or on cancel. If the host does not show a six-digit code, an existing slot is occupied or the host requests forgetting a bond, stop. Never post a PIN or raw diagnostic dump.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Sender offline | Check Local Network permission, the same network, multicast discovery, and that the phone stayed on the no-internet hotspot. `link`, `ready` and `mdns` show the board side. |
| Online but no pointer | Check Air Mouse and wrist event counts. Look at `target`, `mounted`, `active` and `client`. Try a known USB data cable, not a charging cable. |
| Waiting on Bluetooth | Check `enrolled`, `secure`, `subscribed` and `keyboard`. Without a verified phone bond, use USB. |
| Unexpected movement or typing | Release gestures, switch to Glasses, stop the sender and verify the previous host released all inputs. Check target and field before resuming. |
| Build fails | Check pinned tools, stock core and private local log. Never upload the log, a build folder or the device image with a bug report. |

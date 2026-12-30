# Pulse EasyClick P3 enclosure

Print one cradle, one FlexKey lid and one removable battery bridge. The nominal closed case is **74 × 54 × 13.6 mm** excluding screw heads and switch lever. This is a fit prototype, not a sealed or impact-rated enclosure. Check the actual parts before powering or charging anything.

## Parts to gather

Dimensions below are in millimetres. Component sizes are design targets, not guaranteed fits.

| Qty | Part | What to check before ordering |
|---:|---|---|
| 1 | Seeed Studio XIAO ESP32S3 | Standard bare board, no headers or add-on modules. Use a USB-C data cable for programming. |
| 1 | Protected rechargeable 1S LiPo pack | Nominal 3.7 V, 500 mAh target, flat 40 × 25 footprint, **3–4 thick overall** including wrap, protection board, tape and folds. Verify charge voltage, permissible charge current and discharge rating against the actual board and load. |
| 1 | Adhesive external antenna with coax | Use a compatible 2.4 GHz antenna and matching board connector. Left-bay reference: 40 × 10 × 1.5. Check cable reach and bend radius. |
| 1 pair | Keyed two-pin battery connection | Prefer a factory-terminated pack plus matching insulated board-side pigtail. Right-bay reference for the mated plug: 20 × 7 × 6. Check series, pitch, contact orientation and space for leads; “JST” alone is not a specification. |
| 1 optional | Latching slide switch | At least 1 A DC at 5 V or higher. Plain 8.5 × 3.5 × 3.5 body without ears, rear terminals, lever height 4 and swept footprint at most 5 × 2. Allow at most 5 below the body for insulated terminals and bends. Socket 9.1 × 4.1; slot 6.2 × 2.8. |
| 4 each | M3 × 12 button-head screws and M3 nuts | Heads up to Ø5.8; hex nuts 5.5 across flats × 2.4 thick. No washers. |

Also have a multimeter, insulated test probes, soldering tools, heat shrink, insulating tape and a hand driver. For the switch, use a small amount of electronics-safe adhesive.

## Print and check

Use PETG, millimetres and 100% scale in the supplied orientations. Start with a smooth plate, 0.4 mm nozzle, 0.15 mm layers, four walls and five top/bottom layers. Use your filament manufacturer's temperature profile. Bridge the nut pockets; keep supports out of pockets and slots.

| File | Print orientation | Infill | Mesh X × Y × Z (mm) | Triangles |
|---|---|---:|---|---:|
| [Cradle-P3.stl](Cradle-P3.stl) | Open side up | 20% | 54 × 74 × 12.2 | 7,948 |
| [FlexKey-P3.stl](FlexKey-P3.stl) | PULSE face on bed, posts up | Solid | 54 × 74 × 5.52 | 19,352 |
| [Bridge-P3.stl](Bridge-P3.stl) | Flat face on bed, no supports | 30% | 29.6 × 18 × 4.5 | 8,508 |

Inspect the sliced layers around the paddle, slots and nut pockets. Clear loose strands and burrs with the battery elsewhere. Check that nuts seat flush and the empty paddle springs back.

**Mesh note:** Triangle coordinates and normals are unchanged. All three import as single watertight, consistently wound manifold shells when matching vertices within 0.00000001 mm. Exact-coordinate readers may report 6 boundary edges on the cradle and 16 on the bridge because of near-zero differences below 0.000000000000001 mm. FlexKey has none. If the slicer shows missing walls or filled slots, stop and check the import rather than printing a changed shape.

## Wire with power disconnected

Unplug USB and remove the pack from the work area before soldering. Work only on the disconnected **board-side** harness. Do not cut the pack leads or solder to the cell. If you cannot verify the wiring, leave the battery disconnected.

1. Identify the two underside battery pads on your exact board. On the standard XIAO ESP32S3, the **negative pad is nearer USB-C** and the **positive pad is farther away**, per [Seeed's battery instructions and board diagram](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/). Check the markings and revision before soldering. Do not use 5V or 3V3 in place of the battery pads.
2. Connect the negative conductor directly to BAT−. Connect the positive conductor to BAT+ directly or through the optional switch. For the switch, interrupt only the board-side positive wire. Use continuity on the isolated switch to identify common and the terminal that closes toward the line mark. Insulate every joint and unused terminal. With no switch, leave the pigtail intact and cover the lid opening with insulating tape for bench testing.
3. With USB and battery absent, check continuity from each connector contact to its intended pad, check for shorts and verify both switch positions. Separately measure pack polarity in **DC voltage** mode without bridging the contacts. Never use continuity or current mode across a live pack. Trace the mating contacts to confirm pack + reaches BAT+ and pack − reaches BAT−. Do not trust wire colors or connector keying alone.

**OFF isolates the battery, not USB power.** The series switch must be ON for the board to charge the pack. Without a switch, plugging in the battery can power the board immediately.

## Assemble and test

Orient the cradle with USB-C away from you, board buttons up. The antenna goes left, the plug and optional switch right, and the pack in the middle.

1. **Dry-fit first.** With all power unplugged, seat the XIAO flat on its ledges. Route the battery pigtail under the PCB toward the right. Route the antenna coax through the rear notch to the left. Do not pull on the socket or trap wires beneath a ledge. Attach the antenna flat on the left plastic floor, away from metal and the pack.
2. **Fit the switch, if used.** Insert it from inside the lid. Secure only the fixed sides with small dabs of adhesive. Leave the lever free and enough wire slack to lift the lid. Cure fully away from the battery.
3. **Establish the empty bridge height.** Flip the printed bridge so the flat face is up and the rounded step points down. Seat both ears freely in the cradle notches just below the rim. Note its height, then lift it out. The nominal bay is 27 × 44.5 × 10.35, but the floor-to-bridge gap is only **5.5 mm**.
4. **Check the disconnected pack.** Lay it flat, label up, leads toward the board and out to the right. No tape on the pouch. Reseat the bridge. It must sit at the same height as before with visible space above the pack. Do not fold, clamp or compress the pouch. Keep all wires, connectors, screws and terminals clear of the pouch, bridge seats, paddle and screw posts. Stop if any part rocks, pinches or touches the pouch from above.
5. **Test closure unpowered.** Fit the nuts underneath. The lid must settle freely and capture the bridge; never use screws to close a gap. Confirm USB access, full switch travel and paddle release without holding BOOT. Reopen and inspect the routing.
6. **Power up.** With USB unplugged and switch OFF if fitted, recheck polarity, connect the pack and close the lid. Hand-snug screws diagonally. Switch on. Check startup, paddle press/release, double-click recognition and pointer motion with the intended firmware and paired host. Stop if BOOT stays pressed, the board resets unexpectedly or anything heats up.
7. **Charge only after verifying compatibility.** Attend the first charge on a nonflammable surface. Stop use for heat, odor, swelling or damage. Never charge a suspect pack. To open the enclosure, disconnect USB, switch off, lift the lid only enough to unplug the pack without tugging wires, then lift the bridge straight up.

These are assembly and acceptance checks to perform, not test results. Physical fit, retention, cable routing, radio range, button life, firmware behavior and charging have not been verified by the mesh checks.

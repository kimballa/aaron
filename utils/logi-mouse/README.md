# Logitech mouse onboard bindings

These commands run on macOS with the Xcode Command Line Tools. Plug the mouse in
with a USB data cable and select a writable onboard profile. The commands work
with directly connected Logitech HID++ mice that expose compatible 255-byte
onboard profiles in formats 2 through 5. The G703 HERO uses format 4.

## Inspect and change a binding

```sh
make
./list-devices
./dump-bindings DEVICE
./set-forward DEVICE SLOT --dry-run
./set-forward DEVICE SLOT
./dump-bindings DEVICE
```

Replace `DEVICE` with the first column from `list-devices`. It includes the USB
location, so run the list again after switching USB ports. Replace `SLOT` with
the 1-based row for the physical button in the **Normal bindings** table. The
front thumb button is slot 5 on the G703. Check the button layout for other models
before choosing a slot. The dump includes the raw four-byte assignment and its
decoded action, including the alternate G-Shift layer.

`set-forward` assigns standard USB mouse Button 5. It saves the original sector
to `${XDG_STATE_HOME:-$HOME/.local/state}/logi-mouse/` (overridable with
`LOGI_MOUSE_BACKUP_DIR`), changes the selected assignment, recomputes the
checksum, and checks the complete sector after writing. A dry run reads and shows
the change without writing to the mouse. Quit other Logitech configuration
utilities before changing onboard memory.

To restore the selected button, use the backup path printed by the write.

```sh
./set-forward DEVICE SLOT --restore /path/to/backup
```

The restore checks that the rest of the live profile still matches the backup.

## What the write does

The helper uses macOS IOKit to send Logitech HID++ requests to feature
`0x8100`. It reads the active sector in 16-byte chunks and changes the selected
four-byte entry to `80 01 00 10`. It updates the CRC-16/CCITT-FALSE checksum,
writes that sector back, and reads it again to verify the result. The assignment
persists in the mouse's nonvolatile memory and takes one write. The front button
sends the same mouse event on macOS and Windows. Windows exposes it to apps as
the second extra mouse button, `XBUTTON2`. Each app decides how to handle it.
See [HID++ onboard profile encoding](https://github.com/orthory/lowtech/blob/main/src/onboard.rs)
and [Windows mouse-button messages](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-xbuttondown).

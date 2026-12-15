# ScopeAir ARM sender for DSO2D15

Build and test the Linux ARM sender on a development computer. No oscilloscope, private configuration, firmware image or upstream checkout is needed for the self-test. The build produces a local component archive only. There is no device updater, application image, launcher patch, or installation command in this kit.

## Test on a clean checkout

Use Python 3.10 or newer and GNU Arm Embedded GCC with `arm-none-eabi-gcc` on PATH. The tested compiler was 14.3.1. The compiler targets ARM926EJ-S, ARM state, little endian, soft float and Linux EABI. The program has its own startup and system calls. It uses no C runtime or dynamic loader.

The self-test also needs Unicorn and pyelftools. Install them in an isolated Python environment. Run from the repository root.

```sh
python -m pip install unicorn==2.1.4 pyelftools==0.33
python -B tools/build_scope.py --self-test
```

For a compiler outside PATH, add `--cc` followed by the path to the compiler executable. The build tool itself runs offline.

- The test creates a fresh temporary pairing ID independently of any local site configuration. It compiles twice in different directories, compares both ELF and tar byte for byte, checks the ELF entry point and stack flags, and verifies the exact archive members. The temporary build is discarded on completion. Different test runs choose different IDs.
- The test runs the compiled ARM code in Unicorn. The display, USB files, local instrument API, child processes and clocks are simulated. The 32 watcher cases cover incorrect media, recovery flags, startup retry limits, stop and reattachment. The 25 session cases cover stale command rejection, one fresh simulated source command, short and long records over both read paths and delayed or failed display notices.
- Passing these tests does not establish electrical safety, physical hot-plug behavior, acquisition accuracy, or compatibility with a particular unit. No simulated output command leaves the test process.

## Build for a locally paired board

Use the same single definition of `SCOPE_ID` as the board project in the private, untracked file `private/site.h`. If you only need the ARM component, generate 16 random bytes locally, encode them as 32 lower-case hexadecimal characters and use that string as the macro value. Keep any existing board profile intact.

```c
#define SCOPE_ID "<replace with your own 32 hex characters>"
```

```sh
python -B tools/build_scope.py
```

The definition must be a quoted string of exactly 32 lower-case hexadecimal characters. Avoid conditional definitions and duplicate macros. The tool reads that token, validates its length and alphabet, then emits a one-line temporary header for GCC. The board's site header never enters the ARM compiler. The pairing ID is present in the resulting ELF and on the USB volume. It identifies a board and provides no authentication. Use an isolated, trusted network. This build does not authenticate clients. Add authentication before using it outside that boundary.

The files under `out/arm/` are local build output. Repeated builds with the same source, compiler, options and ID should give the same bytes. Use `SHA256SUMS` to compare them.

| Output | Contents |
| --- | --- |
| `scopeair-arm.elf` | ARM sender, auto-start watcher, passive recovery waiter and local command client |
| `65-scopeair-components.tar` | Five files under `65-scopeair/`. Includes the same ELF as `rootfs/usr/bin/scopeair`, the panel helper, four menu items in one file, module description and component removal script |
| `SHA256SUMS` | SHA-256 of the two local artifacts |

The tar is an input to a separately reviewed integration. It cannot be selected in the scope's firmware update menu. Keep all local outputs, configuration, backups, logs, identifiers, screen captures, factory binaries, upstream release packages, recovery media and device-specific installation scripts out of source control and release assets. Do not distribute proprietary firmware or credentials.

## Integration contract

The reference interface is the [dsomod v0.11.0 project](https://github.com/smhgzll/hantek_dso2000_custom_firmware/tree/v0.11.0) for Hantek DSO2000. Review its source, licensing, module layout, menu and recovery documentation in your own development environment. The protocol adapter relies on that version's local `dsomod scpi`, `wave`, `toast`, instrument socket, keypad mapping and menu actions. The shared command table uses the instrument command names from the upstream vocabulary plus ScopeAir policy. Its presence says which command forms the parser accepts. Test actual behavior on the authorized target separately.

1. Work in an isolated emulator first. Supply your own compatible, authorized environment and a tested recovery path. The native identity check targets DSO2D15 with the 250418 application. Matching that response alone does not verify the physical board, its installed software, or compatibility with a modification.
2. Keep all owner-specific installation checks outside this repository. The integrating launcher must independently verify the exact board, approved application and launcher, firmware components, module versions, startup state, available space and recovery path. Preserve manufacturer files, calibration, bootloader, kernel, hardware state and rollback data. An unknown prior installation, unknown mount or missing check must fail closed. Never overlay this component on an existing installation without validating its ownership, dependencies and uninstall behavior.
3. The integrating launcher owns the verified normal-boot marker `/tmp/scopeair.bind/active`. It must exist only during a verified compatible application session. Do not create a dummy marker to skip integration checks. After verification the launcher may start `/usr/bin/scopeair --auto-watch` once in the background with standard streams detached. It must keep its recovery handler independent of USB and stop the bridge and remove the marker on recovery or removal. The passive `--await-safe` mode only waits for a signal. Nothing here mounts or replaces an application, repairs a damaged system, or automatically edits boot scripts. The removal script cleans up only the three runtime files owned by this component.
4. The system mounts the front FAT volume at `/mnt/udisk`. The board supplies `SCOPEID.BIN` containing the exact 32 ASCII bytes without a newline, a 768512-byte `SCOPEAIR.BIN` beginning with `SCOPEAIR`, and a 4096-byte `AIRCTRL.BIN` beginning with `SACTRL01`. The sender uses directory-relative file descriptors and rechecks the files before starting. It never formats or mounts a drive.
5. Test no media, ordinary media, wrong ID, partial files, unavailable app, safe boot, restore, removal, reattachment and a stopped session before testing normal operation. Check the original application and settings again after recovery. Test recovery independently of the normal application. Keep a verified backup under the owner's control.

A paired normal start grants **Air + Output**. This permits fresh remote requests to change generator settings. Initial identity verification does not turn outputs on or off. The instrument may have retained its previous state. Stop, disconnection and a lost acknowledgement cannot undo an action that already took effect.

On the reference menu F5 stops the bridge and disables auto-start until reboot, including after reattachment. After stopping, F2 selects view, F3 allows normal control and F4 also permits generator writes. Check labels because other modules can change menu positions. Without a manual stop, allow two consecutive one-second polls with the pairing file absent after the system detects removal. Startup attempts are capped at five per attachment. Rejected or uncertain writes are never resubmitted automatically. A multi-page capture attempts a single asynchronous display notice. The notice does not report measured acquisition status.

## Scope of reproducibility

This source reproduces the ARM component and its CPU tests. A device-specific 0.7.0 to 0.8.0 update depends on the original private installation, verified files, recovery state and authorized external components. Those inputs and the updater are intentionally excluded. Compiling this project does not reproduce or authorize that update.

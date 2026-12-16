# The RBI Kernel

The [RBI Kernel](https://os.etworks.xyz/) writes everything it shows on screen to its serial port
too, and reads keys from it. RB-Term gives it a terminal: in QEMU, over TCP, or on a real PC
through a serial cable.

## In QEMU

1. Install QEMU: `sudo pacman -S qemu-system-x86` on Arch, or the QEMU installer on Windows (add
   its folder to PATH).
2. Get the RBI Kernel: on Arch and CachyOS, `sudo pacman -S rbi-kernel` from the
   [RBI packages](https://packages.etworks.xyz/) puts it where RB-Term looks
   (`/usr/share/rbi-os/rbi-kernel.iso`). Otherwise download `rbi-kernel.iso` from the
   [RBI OS releases](https://github.com/Edx-X11/RBI-OS-/releases).
3. If you downloaded it, set **RBI Kernel image** in RB-Term's Settings to that file.
4. Open the **RBI Kernel (QEMU)** profile.

RB-Term runs

```sh
qemu-system-x86_64 -M q35 -m 256M -display none -serial stdio -no-reboot -cdrom rbi-kernel.iso
```

so QEMU shows no window of its own: the kernel's console is the tab. Type at the `rbi>` prompt as
on the kernel's own screen. Closing the tab stops QEMU; `reboot` at the prompt does too.

## Over TCP

If QEMU is already running elsewhere with `-serial tcp::4444,server,nowait`, the **RBI Kernel
(QEMU over TCP)** profile connects to it. Change the host and port in its profile.

## On a real PC

Connect the PC's serial port (COM1) to yours with a null-modem cable or a USB serial adapter,
boot the RBI Kernel on it, and open **RBI Kernel (serial)**. It talks at 38400 baud, the speed the kernel sets. Set the port in its profile:
`/dev/ttyUSB0` for most USB adapters on Linux (you may need to be in the `uucp` or `dialout`
group), or `COM3` and so on on Windows.

## Colours

The kernel sends its colours to the serial port as terminal colour codes (`ESC [ 38;2;r;g;b m`),
so its `[ ok ]` lines, prompt and errors come through in Rose, as on its own screen, and `clear`
clears RB-Term's tab too. It reads RB-Term's keys the same way: Enter, Backspace and letters work;
arrows and function keys are skipped for now.

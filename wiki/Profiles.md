# Profiles

A profile is what a tab runs. RB-Term starts with five:

| Profile | What it runs |
| --- | --- |
| **Shell** | your own shell: `$SHELL` on Linux; PowerShell 7, Windows PowerShell or cmd on Windows. On Linux it runs `gromfetch` when it opens, if gromfetch is installed. |
| **RBIScript** | `rbis`, the [RBIScript](https://script.etworks.xyz/) REPL |
| **RBI Kernel (QEMU)** | boots the RBI Kernel in QEMU, with its serial console in the tab. See [[The RBI Kernel]]. |
| **RBI Kernel (serial)** | a serial port at 38400 baud, the RBI Kernel's speed: `/dev/ttyUSB0` on Linux, `COM1` on Windows |
| **RBI Kernel (QEMU over TCP)** | `127.0.0.1:4444`, for a QEMU started with `-serial tcp::4444,server,nowait` |

Pick one from the **+** button's menu, or start RB-Term with `--profile "RBI Kernel (QEMU)"`.
`rb-term --list-profiles` lists them.

## Your own profiles

Profiles live in the settings file (see [[Settings]]), one section each:

```ini
[profile Pico]
type=serial
port=/dev/ttyACM0
baud=115200
about=My Raspberry Pi Pico

[profile Build box]
type=program
command=ssh maddie@buildbox
workingDirectory=/home/maddie/Projects

[profile Shell]
runOnStart=baafetch
```

| Key | For | Meaning |
| --- | --- | --- |
| `type` | all | `program`, `serial` or `tcp` |
| `command` | program | the command line; empty means your shell. Quote words with spaces. |
| `runOnStart` | program | typed into the shell once it starts |
| `workingDirectory` | program | where it starts; empty means your home folder |
| `port`, `baud` | serial | the port and its speed |
| `host`, `tcpPort` | tcp | where to connect |
| `about` | all | shown in the profile menu |

A section named after a built-in profile changes it, like `[profile Shell]` above.

# Build AllyPad 1.0

The Windows x64 release is built from C with [Zig 0.14.1](https://ziglang.org/download/#release-0.14.1). The app and its Windows version information display the internal build number **1.10**.

## Reproduce the release

Use the [v1.0 source archive](https://github.com/Dangerismo/AllyPad/archive/refs/tags/v1.0.zip) or check out the `v1.0` tag. Put Zig 0.14.1 on your PATH. From the project root, run these commands in Git Bash on Windows x64 or a POSIX shell on Linux x64.

```sh
zig version
sh Source/build.sh
sh Source/test.sh
```

The build produces `build/AllyPad_1.0.exe`. To verify it, run this from the project root with GNU coreutils.

```sh
(cd build && sha256sum -c ../SHA256SUMS.txt)
```

Or use PowerShell on Windows. The comparison should return `True`.

```powershell
(Get-FileHash .\build\AllyPad_1.0.exe -Algorithm SHA256).Hash -eq ((Get-Content .\SHA256SUMS.txt) -split '\s+')[0]
```

## What goes into the EXE

[main.c](Source/main.c) builds the app. [fpsworker.c](Source/fpsworker.c) builds its embedded FPS helper. The resource compiler also embeds [the notices](THIRD_PARTY_NOTICES.txt) byte for byte. Keep their original line endings.

On the first build, [dependencies.sh](Source/dependencies.sh) uses `curl` and `tar` to fetch two files into `build/`. It verifies SHA-256 before compilation using `sha256sum` or Windows `certutil`.

| File | Upstream source | Purpose |
| --- | --- | --- |
| `ViGEmClient.dll` | [vgamepad 0.2.0](https://pypi.org/project/vgamepad/0.2.0/#files) | Sends controller input to ViGEmBus |
| `PresentMon-2.6.1-x64.exe` | [Intel PresentMon 2.6.1](https://github.com/GameTechDev/PresentMon/releases/tag/v2.6.1) | Measures frame times |

For an offline build, place those exact files in `build/` first. The same checksum checks apply. Sunshine and Moonlight are optional runtime downloads.

## Tests

`sh Source/test.sh` runs four native test programs with assertions enabled. They cover controller input, frame time calculations, packet handling, desktop shortcuts and Steam shortcut files. They use synthetic inputs and need no paired devices.

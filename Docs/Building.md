# Building WiiStation

WiiStation links against the libogc2 bundled in `lightrec+Libogc2.zip`
(May 2023). That libogc2 sets up newlib's per-thread state (`struct _reent`)
itself, with the layout of the newlib it was built with (1096 bytes,
newlib 4.2). It must be built with a devkitPPC that ships that newlib.

**devkitPPC r45 and later (newlib 4.4) do not work.** They only link with
workarounds, and the resulting `.dol` corrupts memory once threads and file
I/O are used: it crashes when a game is loaded (`Exception (DSI)` with
`SRR0 00000000`). `Gamecube/toolchain_check.c` stops such a build at compile
time.

## With Docker (recommended)

Use the image the nightly builds use, `devkitpro/devkitppc:20220821`.
From the repository root (Linux/macOS shell, or Git Bash on Windows):

```sh
docker run --rm -v "$PWD:/src" -w /src devkitpro/devkitppc:20220821 sh -c '
  set -e
  command -v unzip >/dev/null || (apt-get update -qq && apt-get install -y -qq unzip zip)
  unzip -q -o lightrec+Libogc2.zip -d /tmp/tc
  kit=/tmp/tc/lightrec+Libogc2
  cp -r "$kit/libogc2" "$DEVKITPRO/"
  cp "$kit/devkitPPC/base_rules" "$DEVKITPPC/"
  cp -r "$kit/devkitPPC/powerpc-eabi/." "$DEVKITPPC/powerpc-eabi/"
  cp libSDL.a "$DEVKITPRO/portlibs/wii/lib/libSDL.a"
  ln -sf libOpengx.a deps/opengx/lib/libopengx.a
  make Wii_Release -j4'
```

The result is `Gamecube/WiiSXRX_Release.dol`; copy it to
`sd:/apps/WiiStation/boot.dol`.

On Windows the working copy must have LF line endings for the Makefiles
(`git config core.autocrlf input` before cloning, or build from
`git archive HEAD`).

## Without Docker

Install a devkitPPC of that era (the image has devkitPPC r41-2, gcc 12.1, newlib 4.2.0) and unpack
`lightrec+Libogc2.zip` over `$DEVKITPRO` as in the commands above.

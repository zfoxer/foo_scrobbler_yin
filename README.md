# Foo Scrobbler for fooyin

A Last.fm scrobbler plugin for [fooyin](https://github.com/fooyin/fooyin), ported from
[Foo Scrobbler](https://github.com/zfoxer/foo_scrobbler_mac) for foobar2000.

Version 2.0.2 — © 2026 Konstantinos Kyriakopoulos — MIT licensed ([LICENSE](LICENSE)).

This plugin links against fooyin, which is GPL-3.0; binaries built from this source are
therefore subject to the GPL-3.0 when distributed.

Submits tracks based on precise playback rules, caches scrobbles when offline, and operates
silently after a one-time authentication.

For behaviour, defaults and limits, see the [User Guide](https://github.com/zfoxer/foo_scrobbler_mac/wiki)
and the [Technical Description](https://github.com/zfoxer/foo_scrobbler_mac/wiki/Technical).
Both describe the macOS build, but the scrobbling logic is the same code.

## Features

- Rule-based submission: scrobbles only when playback is meaningful (≥ 50% or ≥ 240 s)
- Automatic offline caching, with queued scrobbles submitted later
- Accurate Now Playing handling, aligned with the Last.fm Scrobbling 2.0 API
- Batch submission, per-scrobble backoff, rate-limit cooldown and daily budget
- Radio stream and dynamic source support
- Exclusion filtering by regular expression or FooScript expression
- Configurable console logging

## Requirements

- **fooyin 0.14.0 or later, built from source with development files** — see below
- CMake 3.21 or newer
- Qt 6 (Core, Network, Widgets)
- A C++23 compiler (tested with Clang 22 and GCC 14)
- A Last.fm API account

### fooyin development files

A fooyin installed from a package manager or Flatpak is **not sufficient**: those do not
ship the headers and CMake files a plugin needs. fooyin must be built from source with
`INSTALL_HEADERS=ON`, which is **off by default** (change **v0.14.0** to the latest stable version):

```bash
git clone --branch v0.14.0 --single-branch https://github.com/fooyin/fooyin.git
cd fooyin
cmake -B build -DCMAKE_INSTALL_PREFIX="$HOME/.local" -DINSTALL_HEADERS=ON
cmake --build build
cmake --install build
```

### Last.fm API credentials

Visit <https://www.last.fm/api/account/create> to obtain an API key and
shared secret, then export both:

```bash
export LASTFM_API_KEY='your-api-key'
export LASTFM_API_SECRET='your-api-secret'
```

They are read at configure time and compiled into the plugin. They are never cached in
`CMakeCache.txt`; the build refuses to configure without them. Take care not to leak them
accidentally, for example in public commits, logs, screenshots or copied shell output.

## Building

```bash
cmake -B build -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH="$HOME/.local" \
      -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build
cmake --install build
```

Adjust both prefixes to wherever fooyin was installed. The plugin is installed to
`<prefix>/lib/fooyin/plugins/`, which fooyin scans on startup, so no root access is needed.

To rebuild after changing sources, `cmake --build build && cmake --install build` is enough.
The credentials only need to be present when CMake itself re-runs.

You can keep your built plugin lib (.so file) and use it with new fooyin installations
without compiling fooyin after each new release, as long as the plugin API remains unchanged.

## Usage

Restart fooyin. **Foo Scrobbler** appears in the plugin list, and a **Last.fm** entry is added
to the Playback menu.

1. Playback → Last.fm → **Authenticate**. A browser window opens, then grant access to your
   Last.fm account following the instructions. This is needed only once.
2. Confirm the result under Settings → Integrations → Foo Scrobbler → General, where
   Status should read *Authenticated as …*.
3. Play something! Tracks are submitted once they satisfy the playback rules.

If you also use fooyin's built-in scrobbler, disable one of them (you know which one!)
since two authenticated scrobblers will submit duplicates.

### Settings

Settings → Integrations → Foo Scrobbler, in four tabs:

- **General** — console log level, Playback menu visibility, authentication status
- **Scrobbling** — Now Playing notifications, media-library-only submission, dynamic sources
- **Tags** — the scripts used for artist, album artist, title, album and MusicBrainz track ID
- **Exclusions** — regular expressions, script templates, and a free-form script expression

### Scripting

Tag and exclusion scripts use fooyin's **FooScript**, not foobar2000 Title Formatting. The
syntax is very close — `%field%`, `[conditional]`, `$function()` — but field names are
fooyin's and string literals use double quotes:

```text
[%artist%]
$if($stristr(%comment%,"Interview"),1,)
```

## How the port works

The foobar2000 Foo Scrobbler sources are compiled with minor modifications. `shim/` implements
the small part of the foobar2000 SDK they use — roughly thirty symbols — on top of fooyin and
Qt, and CMake force-includes it into every translation unit with `-include`. The sources
therefore never reference the shim, and remain shared with the macOS and Windows builds.

Nothing in `shim/` is derived from the foobar2000 SDK; it was written from how this codebase
calls the API.

## Related

- [Foo Scrobbler for macOS](https://github.com/zfoxer/foo_scrobbler_mac)
- [Foo Scrobbler for Windows](https://github.com/zfoxer/foo_scrobbler_win)

## Changelog

<details>
<summary><strong>Expand</strong></summary>

<pre>
2.0.2    2026-10-23
Port to new plugin and scripting APIs of fooyin v0.14.0.
Resolve script fields like %artist% and %title% using fooyin internals.
Make "Path contains" exclusions match whole file paths.
Make settings text and combo fields align across tabs.

2.0.1    2026-10-20
Extend handling of NowPlaying for Stop/Pause on all use cases.
Fix console logging of per-scrobble Last.fm refusals within batches.
Fix parsing of local tracks without Artist field, to avoid NP dispatch.

2.0.0    2026-08-25
Replace JSON key scanners with a strict parser written from scratch.
Make worker HTTP cancellable so exit doesn't block on a stalled socket.
Detect and handle Last.fm per-track scrobble refusals of dispatched batches.
Refresh pending metadata by queue entry id.
Catch regex errors at match time.
Set the maximum daily scrobble submission budget to 900 from 2600.

0.9.0    2026-08-10
Initial release for fooyin.
Tag and exclusion scripts use FooScript instead of foobar2000 Title Formatting.
</pre>

</details>

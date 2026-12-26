# Foo Scrobbler for fooyin

A Last.fm and ListenBrainz scrobbler plugin for [fooyin](https://github.com/fooyin/fooyin), ported from
[Foo Scrobbler](https://github.com/zfoxer/foo_scrobbler_mac) for foobar2000.

Version 2.5.3 — © 2026 Konstantinos Kyriakopoulos — MIT licensed ([LICENSE](LICENSE)).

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
- ListenBrainz scrobbling, and Last.fm and ListenBrainz statistics
- Exclusion filtering by regular expression or FooScript expression
- Configurable console logging

## Requirements

- fooyin 0.16.0 or later
- CMake 3.21 or newer
- Python 3
- Qt 6.4 or newer (Core, Network, Widgets)
- A C++23 compiler (tested with GCC 12 and 14, and Clang 23)
- A Last.fm API account

### fooyin SDK

`sdk/` holds fooyin's official plugin SDK (0.16.0, Qt 6.4), so fooyin no longer needs to be
built from source. At runtime the plugin uses the libraries of the installed fooyin.

### Last.fm API key

Visit <https://www.last.fm/api/account/create> to obtain an API key and
shared secret, then export both:

```bash
export LASTFM_API_KEY='your-api-key'
export LASTFM_API_SECRET='your-api-secret'
```

They are read at configure time by `src/tools/gen_header.py` and compiled into the plugin.
They are never cached in `CMakeCache.txt`; the build refuses to configure without them. Take care not to leak them
accidentally, for example in public commits, logs, screenshots or copied shell output.

## Building

```bash
cmake -B build -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build
cmake --install build
```

The plugin is installed to `<prefix>/lib/fooyin/plugins/`, which fooyin scans on startup, so no
root access is needed.

To rebuild after changing sources, `cmake --build build && cmake --install build` is enough.
The API key and secret only need to be present when CMake itself re-runs.

You can keep your built plugin lib (.so file) and use it with new fooyin installations
without compiling fooyin after each new release, as long as the plugin API remains unchanged.

## Prebuilt binary

The [Releases](https://github.com/zfoxer/foo_scrobbler_yin/releases) page has a prebuilt
x86_64 `fyplugin_foo_scrobbler_yin.so` for fooyin 0.16. Install it from Settings → Plugins →
**Install…**, or copy it to `~/.local/lib/fooyin/plugins/` (Flatpak:
`~/.var/app/org.fooyin.fooyin/.local/lib/fooyin/plugins/`). Outside Flatpak it needs glibc 2.34
and Qt 6.4 or newer, as on Debian 12 and Ubuntu 24.04. No compiler or Last.fm API key is
needed.

## Usage

Restart fooyin. **Foo Scrobbler** appears in the plugin list. Once authenticated, it adds a
**Scrobbling** entry to the Playback menu, with a pause and a statistics item for each signed-in service.

1. Settings → Integrations → Foo Scrobbler → Services → **Authenticate**. A browser window
   opens; allow access to your Last.fm account there. This is needed only once.
2. Back in fooyin, click **Complete Authentication**. Status should then read
   *Authenticated as …*.
3. For ListenBrainz, paste your user token from <https://listenbrainz.org/settings/> into
   **User token** and click **Authenticate**.
4. Play something! Tracks are submitted once they satisfy the playback rules.

If you also use fooyin's built-in scrobbler, disable one of them (you know which one!)
since two authenticated scrobblers will submit duplicates.

### Settings

Settings → Integrations → Foo Scrobbler, in four tabs:

- **Services** — Last.fm and ListenBrainz authentication (Authenticate / Clear Authentication)
- **Scrobbling** — Now Playing notifications, media-library-only submission, dynamic sources, console log level, Playback menu visibility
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

The foobar2000 Foo Scrobbler sources are compiled with minor modifications. `src/shim/` implements
the small part of the foobar2000 SDK they use — roughly thirty symbols — on top of fooyin and
Qt, and CMake force-includes it into every translation unit with `-include`. The sources
therefore never reference the shim, and remain shared with the macOS and Windows builds.

Nothing in `src/shim/` is derived from the foobar2000 SDK; it was written from how this codebase
calls the API.

## Related

- [Foo Scrobbler for macOS](https://github.com/zfoxer/foo_scrobbler_mac)
- [Foo Scrobbler for Windows](https://github.com/zfoxer/foo_scrobbler_win)

## Changelog

<details>
<summary><strong>Expand</strong></summary>

<pre>
2.5.3    2026-12-29
Extend the Last.fm stats with more metrics.
Add ListenBrainz stats support via the Playback menu -> Scrobbling -> ListenBrainz Statistics.
Submit the remaining MusicBrainz IDs to ListenBrainz.
Read the UFID tag in MP3 files when needed.
Pause scrobbling separately for each service via the Playback menu.
Move the FooScript exclusion text field to its own section.
Scrobble tagged HTTP files like local files.
Accept radio titles with square brackets and longer non-Latin titles.
Fix tag edits and exclusion changes to apply until the end of the track.
Keep caching scrobbles after a session expires until user re-authenticates.
Match exclusion entries as plain text too, for names like A$AP Rocky.
Fix a queue stall when Last.fm keeps returning error 8 for one track.
Retry scrobbles when Last.fm sends an invalid reply (outside the error code range).

2.5.0    2026-12-09
Add Last.fm stats support via the Playback menu -> Scrobbling -> Last.fm Statistics.
Add ListenBrainz scrobbling support.
Add handling of the new Last.fm error code 33 for methods with Pro requirement as temporary.
Build against fooyin's official plugin SDK in sdk/, instead of a fooyin built from source.

2.0.3    2026-12-01
Debounce NP dispatch when rapidly traversing tracks.
Move the authentication flow launch to the Settings pane.
Treat 10 & 26 Last.fm error codes as temporary.
Omit the authentication URL from the console log.
Generate the Last.fm credentials header with src/tools/gen_header.py, as on macOS.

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

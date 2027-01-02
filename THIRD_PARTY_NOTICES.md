# Third-Party Notices

FooPipe's own code is under the MIT License (see [LICENSE](LICENSE)). It
continues [UPipe](https://github.com/abraham-ny/UPipe) by Abraham, also MIT;
his copyright notice is kept in `LICENSE`.

FooPipe does not contain code copied from NewPipe, NewPipe Extractor or other
apps (for example YouTouch, which is GPL). It is inspired by NewPipe's ideas only.

## Programs bundled in the Ubuntu Touch click

A confined Ubuntu Touch app can only run programs from its own package, so the
release clicks contain two separate programs. FooPipe starts them as separate
processes and does not link against them. CI downloads the official builds
from the upstream release pages and checks their published SHA-256 sums
(`.github/workflows/release.yml`).

| Program | Used for | License | Source |
|---|---|---|---|
| **yt-dlp** (standalone build) | finding the stream addresses of videos | Unlicense (public domain) | https://github.com/yt-dlp/yt-dlp |
| **Deno** (arm64 and amd64 clicks only) | solving YouTube's JavaScript challenge for yt-dlp | MIT | https://github.com/denoland/deno |

In the click they are in `yt-dlp/` and `deno`. Their license texts are
included in the click:

- `yt-dlp/_internal/THIRD_PARTY_LICENSES.txt` – shipped by yt-dlp itself, with
  the full license texts of everything inside its standalone build.
- `licenses/deno-LICENSE.md` – Deno's license.

### Inside the yt-dlp standalone build

The yt-dlp build contains a Python runtime and libraries. yt-dlp lists them in
its `THIRD_PARTY_LICENSES.txt`; on Linux these are:

| Component | License |
|---|---|
| Python | PSF-2.0 |
| bzip2 | bzip2-1.0.6 |
| libffi, Expat, curl-impersonate, c-ares, nghttp2, ngtcp2, nghttp3, brotli, curl_cffi, charset-normalizer, urllib3, Jeepney, Astring | MIT |
| cffi | MIT-0 |
| OpenSSL 3, BoringSSL, Tornado, requests, cryptography | Apache-2.0 |
| SQLite | Public domain |
| liblzma | 0BSD |
| mpdecimal | BSD-2-Clause |
| PyCryptodome | Public domain and BSD-2-Clause |
| libuuid, zstd, httpx, pycparser, idna, SecretStorage, websockets | BSD-3-Clause |
| zlib | zlib |
| curl | curl |
| ncurses | X11-style (distribute-modifications variant) |
| GNU Readline | GPL-3.0-or-later |
| mutagen | GPL-2.0-or-later |
| libstdc++, libgcc | GPL-3.0 with GCC Runtime Library Exception |
| libintl | LGPL-2.1-or-later |
| libidn2, libunistring | LGPL-3.0-or-later |
| libidn2 Unicode data | Unicode-TOU and Unicode-DFS-2016 |
| certifi | MPL-2.0 |
| Meriyah | ISC |

The exact list can change with each yt-dlp release; the
`THIRD_PARTY_LICENSES.txt` in the click is always the one that belongs to the
bundled build. The source code of these components is available from the
original projects (yt-dlp names them in that file and offers help if a source
can't be found).

The GPL and LGPL parts are inside yt-dlp, a separate program that is only
shipped alongside FooPipe. They don't change the license of FooPipe's own code.

### Deno

Deno is MIT-licensed. Its binary contains V8 (BSD-3-Clause) and many Rust
crates under MIT, Apache-2.0 and similar licenses. See
https://github.com/denoland/deno for the full source and license information.

## Libraries from the system

FooPipe uses Qt 5.15 (LGPL-3.0), Lomiri and media-hub. These come with Ubuntu
Touch or the Linux distribution and are **not** included in the click.

## Adding something new

Any new third-party code or program must be checked for license compatibility
before it is added, and listed here. See [LICENSING.md](docs/LICENSING.md).

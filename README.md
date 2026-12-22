<p align="center">
  <img src="data/cute-preview.svg" alt="" width="72">
</p>

# CutePreview

Hover over a running app in the **Cutefish 1.0 Wayland dock** to see its open windows. Click a preview to switch to that window, or move over it to reveal the red **×** in the top left. Closing a window gives the app a chance to prompt for unsaved work.

![Two Files windows above the Cutefish dock, with the close button visible on the first preview](docs/screenshots/previews.png)

| Open another window | Adjust the preview size |
| --- | --- |
| ![New Window in the Files dock menu](docs/screenshots/new-window.png) | ![Dock Previews settings with the width set to 288 pixels](docs/screenshots/settings.png) |
| Right-click a running app and choose **New Window** when available. | Open **Dock Previews** from the launcher. Drag the slider and hover again to see the change. |

The app icon and name appear once above the previews. Individual titles appear when they add information. The screenshots show a private Cutefish session with sample folders and files.

## Install or update

**[Download CutePreview 1.2.0 for Cutefish 1.0 (amd64)](https://github.com/DebpratimSharma/CutePreview/raw/refs/tags/v1.2.0/cute-preview_1.2.0_amd64.deb)** · [SHA-256](packaging/release.sha256)

Open a terminal in the download folder and run

```sh
sudo apt install ./cute-preview_1.2.0_amd64.deb
```

Save your work, sign out and sign back in. Previews start with the dock. Open **Dock Previews** from the launcher to change their size.

> [!IMPORTANT]
> This changes the system compositor for **all users** at their next login. The package selects a matching build automatically. Stock installations keep the stock compositor features. CustomRes installations keep the fork’s display features. The installer leaves your current session running.

Already cloned the source? Run `./install.sh` in a fresh checkout. It downloads the same package, checks its SHA-256 and asks for administrator access through `sudo`. You can also upgrade an earlier CutePreview installation directly with the Debian package.

## Automatic rebuilds after Cutefish updates

For **stock Cutefish 1.0 nightly on amd64** with the CutePreview 1.2.0 Debian package installed, download the [automatic rebuild add-on](https://github.com/DebpratimSharma/CutePreview/raw/refs/tags/autobuild-v1.1.0/cute-preview-autobuild_1.1.0_amd64.deb) ([SHA-256](packaging/autobuild.sha256)). Run this in the download folder to install the add-on or upgrade from AutoBuild 1.0.

```sh
sudo apt install --no-remove ./cute-preview-autobuild_1.1.0_amd64.deb
```

Cutefish shows a **Rebuilding CutePreview** notification when a build starts. Wait for **CutePreview is ready** before restarting. This second alert means the tests passed and the new compositor is installed. Signing out and back in is enough to load it.

[See both native notifications](docs/screenshots/rebuild.png). If a build fails, **CutePreview rebuild stopped** tells you AutoBuild will retry. Alerts respect your Cutefish notification settings and require an active local Cutefish session. Routine checks stay silent.

APT installs the compiler and [build dependencies](packaging/stock-deps). Future compositor package updates trigger a low-priority systemd job. It downloads the matching revision from the [official Cutefish repository](https://github.com/cutefishos/cutefish-compositor), applies the bundled patches and tests the result as a temporary unprivileged user. The add-on checks the package version and executable again before saving the **new** stock binary for rollback and switching builds. It never restarts the desktop.

There is no resident watcher. A timer checks at boot and every six hours for missed or failed updates. Toolkit and framework updates also trigger a check. When the installed patch is intact, the check skips the download and build.

Internet access, a matching source commit and compatible Cutefish APIs are required. If compilation or tests fail, the updated stock compositor stays in place. An incompatible upstream change may need a new add-on release. Check progress or retry manually with

```sh
journalctl -u cute-preview-rebuild.service -n 40 --no-pager
sudo systemctl start cute-preview-rebuild.service
```

Run `sudo apt remove cute-preview-autobuild` to stop automatic rebuilds and keep the current previews. CustomRes and portable installations use the manual update path.

## Uninstall

```sh
sudo apt remove cute-preview
```

APT removes the rebuild add-on along with CutePreview. You can also run `./uninstall.sh` from the source folder. Use the script for older installations and portable archives. Sign out and back in after removal. Both methods work from a text console.

The installer saves the original executable in `/var/lib/cute-preview/cutefish-compositor.original`. Removal checks the backup before restoring it, removes the settings app, icon and launcher, and keeps personal settings. If an OS update has already replaced the compositor, removal keeps the newer executable and reports where it saved the old backup.

## Supported desktops

The Debian package includes five separate builds for Cutefish 1.0 Wayland on x86-64.

| Desktop | Tested original builds |
| --- | --- |
| Clean [Cutefish OS](https://github.com/cutefishos/cutefish-compositor) | Stock packages [8645efb](https://github.com/cutefishos/cutefish-compositor/commit/8645efb2614b97fb527746e333ab27c5d6e6ecfd), [702ac6c](https://github.com/cutefishos/cutefish-compositor/commit/702ac6cd2cf00cf27524b74dbba31790973aee96) and [17cecd8](https://github.com/cutefishos/cutefish-compositor/commit/17cecd88a32a698d57d249eaeccf076e9a41c731) |
| [CustomRes by selahaddinFurkanYildirim](https://github.com/selahaddinFurkanYildirim/cutefish-compositor-CustomRes) | [fork-2026.12.20c](https://github.com/selahaddinFurkanYildirim/cutefish-compositor-CustomRes/releases/tag/fork-2026.12.20c) and the maintainer’s [41ec9bb](https://github.com/selahaddinFurkanYildirim/cutefish-compositor-CustomRes/commit/41ec9bbe811baafa0105c75c040132768bf71cbe) build |

CutePreview supports both stock Cutefish and the [CustomRes fork](https://github.com/selahaddinFurkanYildirim/cutefish-compositor-CustomRes). You can keep your existing compositor variant.

The package recognizes [exact executable hashes](packaging/targets). An unknown build stops installation before the compositor is replaced. Nightly updates and local recompiles can change that hash. Remove CutePreview before switching forks. For stock upgrades, enable [automatic rebuilds](#automatic-rebuilds-after-cutefish-updates) or follow the manual instructions below. The installer leaves your APT holds unchanged.

### If previews disappear after a system update

With automatic rebuilds enabled, check the service log first and wait for the build to finish. Otherwise, an update to `cutefish-compositor` can replace the patched executable. Run `sha256sum /usr/bin/cutefish-compositor` and check the [supported builds](packaging/targets). If the stock package has replaced CutePreview, remove the old CutePreview package and install the matching release. For other nightlies, see [building from source](#other-stock-nightlies).

## Using the dock

- **Switch windows.** Hover for 280 ms. Click a thumbnail to activate or restore its window. Use the arrows for more windows. Move away to dismiss.
- **Open a new window.** CutePreview uses the app's own menu or desktop action. Cutefish Files and Terminal also support an ordinary second launch. Apps declaring `SingleMainWindow=true`, `X-GNOME-SingleWindow=true` or `X-Cutefish-SingleWindow=true` skip this option. Without a known way to open another window, CutePreview omits the shortcut. Inactive apps keep **Open**.
- **Change the width.** Narrower windows keep their proportions. Pick a maximum of 160–384 logical pixels in steps of 16. **Reset** restores 240. Settings live in `$XDG_CONFIG_HOME/cute-preview.conf` or `~/.config/cute-preview.conf`.

## Build from source

```sh
git clone https://github.com/DebpratimSharma/CutePreview.git
cd CutePreview
```

### Other stock nightlies

For an unmodified Cutefish 1.0 desktop, try the stock builder if your package is newer than the table above.

```sh
./build-stock.sh --deps
```

The optional `--deps` flag asks APT to install development packages. The builder downloads the exact installed compositor package, compares it with the executable on disk, checks out its source revision and tests the patched build in a temporary directory. This requires the original package to remain available from APT and its source to match the dock patches. Newer revisions may require changes.

If the tests pass, extract the resulting `CutePreview-<revision>.tar.gz`, open the `CutePreview` folder and run `./install.sh`. Keep the folder for `./uninstall.sh`. The builder itself leaves the active compositor alone.

### CustomRes and existing build trees

If you built your own [CustomRes compositor](https://github.com/selahaddinFurkanYildirim/cutefish-compositor-CustomRes), use its matching build tree. The default is `~/.local/share/cutefish-compositor-fork`. A separate build directory can be selected by setting `FORK` to the parent of `src/` and `build/`.

```sh
make test
./install.sh
```

Run the build as a regular user. The project uses GCC, GNU Make, Python 3, Git, patch, desktop-file-utils, Mesa, GoogleTest and the Cutefish toolkit and client development files. The compositor build must retain its Git checkout, compiled objects, CMake **Unix Makefiles** metadata and any dependency sysroot used to build it. A local package recognizes the unmodified executable from that build. Start a fresh checkout when switching trees.

### Developer checks

The build applies [dock.patch](dock.patch) and [new-window.patch](new-window.patch) to copies under `build/` and relinks the compositor. The upstream source stays unchanged.

| Command | What it checks or produces |
| --- | --- |
| `make build/core-test && ./build/core-test` | C17 layout, paging, hit testing and pixel conversion. Only a C compiler, Make and libm are needed. |
| `make build/cute-preview && ./build/cute-preview` | Native settings window without installing the patch. |
| `make check` | Native controls, desktop entry, thumbnails, pointer interactions and New Window rules. |
| `make test` | Adds staged installation, upgrade, backup verification, rollback and external replacement tests. |
| `make regression` | Adds upstream shell tests and isolated Wayland sessions. Requires D-Bus, local sockets, Cutefish Terminal, Files and Text Editor. |
| `make autobuild` | Tests update detection, notifications, stale builds and rollback, then creates the optional Debian add-on under `build/`. |
| `make package` | Runs `make test` and creates a portable archive for the selected tree under `build/`. |

To assemble the multi-build Debian package, run `make regression` in separate CutePreview trees, one per [target revision](packaging/targets). Pass those project paths to `python3 packaging/deb.py`. Run `sh tests/deb.sh PACKAGE.deb ORIGINAL...` with the corresponding original executables to check installation, reinstall and removal using fakeroot and a temporary dpkg database.

To test a compositor upgrade, run `sh tests/autobuild-deb.sh CORE.deb ADDON.deb OLD_STOCK NEW_STOCK TESTED_OUTPUT_DIR`. Use a supported old executable, the stock 8645efb executable and the directory containing both tested 8645efb binaries. The test uses fakeroot and a disposable dpkg database.

Release tests use offscreen rendering and isolated installation directories. They do not simulate a hardware login or every graphics driver.

## How previews work

The compositor owns the dock and the window surfaces. A C17 core handles layout, settings and pixel conversion. C++20 connects it to Cutefish's native controls, continuous rounded corners, glass, window model and renderer. No separate background service is needed.

Each hover takes fresh snapshots, reading at most one window per frame. Capture stops when the visible page is ready. Dismissing the popup releases its thumbnails. Minimized windows use Cutefish's saved snapshots when available. A window without a drawable image still has a clickable symbol and title. Normal use saves no window images to disk.

A 240 × 150 RGBA thumbnail takes about 141 KiB of pixel data at 1×. A page holds at most six. New captures are capped at 1.5×. These figures exclude popup surfaces, renderer allocations and existing minimized snapshots. Total session memory has not been measured.

## License

CutePreview's original work is licensed under the [MIT License](LICENSE). Cutefish code retains its [BSD 3-Clause license](LICENSES/Cutefish-BSD-3-Clause.txt). See [third-party notices](NOTICE.md) for credits and bundled components.

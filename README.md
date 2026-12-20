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

The screenshots show a private Cutefish session with sample folders and files.

## Compatibility

> [!IMPORTANT]
> CutePreview patches the system compositor for **all users**. It targets the [CustomRes fork at commit 41ec9bb](https://github.com/selahaddinFurkanYildirim/cutefish-compositor-CustomRes/tree/41ec9bbe811baafa0105c75c040132768bf71cbe) on x86-64 Linux. Other Cutefish builds can have different binaries even at the same revision.

Before a **first install**, run `sha256sum /usr/bin/cutefish-compositor`. The installer accepts this original SHA-256 or a previously recorded CutePreview installation.

```text
ec8a06be38c6eafd232842e551955fc3c662d1d82e0ef2a98033db5222c771c9
```

If yours differs, you can still [build and run the checks](#build-from-source). Leave the system compositor in place.

## Install or update

From a source checkout, complete `make test` first. If you have the **installable archive** produced by `make package`, extract it and open the included `CutePreview` directory. GitHub's source ZIP contains only the source project.

```sh
sudo ./install.sh
```

Save your work, sign out and sign back in. Previews start with the dock at login. The settings app runs only when you open it.

The installer backs up the original executable to `/var/lib/cute-preview/cutefish-compositor.original` and replaces `/usr/bin/cutefish-compositor` on disk. Updates keep the first backup. The current session stays running.

### Uninstall

Keep the project folder available. You can also run this command from a text console if the graphical session fails to start.

```sh
sudo ./uninstall.sh
```

Sign out and back in. The script restores the verified original, removes both patches, the settings app, its launcher and icon, and leaves personal preferences intact. Uninstall before upgrading the compositor or switching forks. Both scripts refuse to overwrite an unrecognized compositor.

## Using the dock

- **Switch windows.** Hover for 280 ms. Click a thumbnail to activate or restore its window. Use the arrows for more windows. Move away to dismiss.
- **Open a new window.** CutePreview uses the app's own menu or desktop action. Cutefish Files and Terminal also support an ordinary second launch. Apps declaring `SingleMainWindow=true`, `X-GNOME-SingleWindow=true` or `X-Cutefish-SingleWindow=true` skip this option. Without a known way to open another window, CutePreview omits the shortcut. Inactive apps keep **Open**.
- **Change the width.** Pick 160–384 logical pixels in steps of 16. **Reset** restores 240. Settings live in `$XDG_CONFIG_HOME/cute-preview.conf` or `~/.config/cute-preview.conf`.

## Build from source

```sh
git clone https://github.com/DebpratimSharma/CutePreview.git
cd CutePreview
```

For just the C17 sizing, paging, hit testing and pixel conversion tests, a C compiler, Make and libm are sufficient.

```sh
make build/core-test
./build/core-test
```

The native settings app needs the Cutefish toolkit and toolkit-base development files and a C++20 compiler. You can try it without installing the dock patch.

```sh
make build/cute-preview
./build/cute-preview
```

### Build the dock

Use GCC, GNU Make, Python 3, patch, desktop-file-utils and Mesa with the Cutefish toolkit and client libraries. CutePreview reuses the matching fork's compiled objects, CMake **Unix Makefiles** metadata and dependency sysroot. By default it looks under `~/.local/share/cutefish-compositor-fork/` for `src/`, `build/` and `sysroot/`.

<details>
<summary>Prepare a separate dependency tree on a Cutefish system with APT</summary>

The upstream build script downloads dependencies and resets its source checkout. Use a fresh directory for it. Review the [pinned build script](https://github.com/selahaddinFurkanYildirim/cutefish-compositor-CustomRes/blob/41ec9bbe811baafa0105c75c040132768bf71cbe/install.sh) before running it. The following commands use its build-only mode.

```sh
(
  set -e
  fork="$HOME/.local/share/cutepreview-deps"
  rev=41ec9bbe811baafa0105c75c040132768bf71cbe
  mkdir -p "$HOME/.local/share"
  mkdir "$fork"
  git clone https://github.com/selahaddinFurkanYildirim/cutefish-compositor-CustomRes.git "$fork/src"
  git -C "$fork/src" checkout --detach "$rev"
  CUTEFISH_FORK_HOME="$fork" CUTEFISH_FORK_BRANCH="$rev" CMAKE_GENERATOR="Unix Makefiles" \
    bash "$fork/src/install.sh" --build-only
)
export FORK="$HOME/.local/share/cutepreview-deps"
```

</details>

For any other location, set `FORK` to the directory containing those three subdirectories. Run `make clean` when switching dependency trees. The build applies [dock.patch](dock.patch) and [new-window.patch](new-window.patch) to copies in `build/` and relinks the compositor.

| Command | What it checks or produces |
| --- | --- |
| `make check` | Builds the app and compositor. Tests the C core, native controls, desktop entry, thumbnails, pointer interactions and New Window rules. |
| `make test` | Also checks staged installation, upgrade and byte-for-byte rollback. Requires the exact supported original in the fork build directory. |
| `make regression` | Adds upstream shell tests and isolated Wayland sessions. Requires D-Bus, local sockets, Cutefish Terminal, Files and Text Editor. |
| `make package` | Runs `make test` and creates `build/CutePreview-Cutefish-1.0-amd64.tar.gz` with binaries, sources, notices and both scripts. |

Run these as a regular user. Tests use software rendering and temporary installation directories. A hardware login and driver-specific rendering still need separate verification.

## How previews work

The compositor owns the dock and the window surfaces. A C17 core handles layout, settings and pixel conversion. C++20 connects it to Cutefish's native controls, continuous rounded corners, glass, window model and renderer. No separate background service is needed.

Each hover takes fresh snapshots, reading at most one window per frame. Capture stops when the visible page is ready. Dismissing the popup releases its thumbnails. Minimized windows use Cutefish's saved snapshots when available. A window without a drawable image still has a clickable symbol and title. Normal use saves no window images to disk.

A 240 × 150 RGBA thumbnail takes about 141 KiB of pixel data at 1×. A page holds at most six. New captures are capped at 1.5×. These figures exclude popup surfaces, renderer allocations and existing minimized snapshots. Total session memory has not been measured.

## License

CutePreview's original work is licensed under the [MIT License](LICENSE). Cutefish code retains its [BSD 3-Clause license](LICENSES/Cutefish-BSD-3-Clause.txt). See [third-party notices](NOTICE.md) for credits and bundled components.

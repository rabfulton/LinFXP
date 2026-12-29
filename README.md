# LinFXP

Move files between remote Linux servers without downloading them to your
desktop first. LinFXP is a native Qt application that lets you browse both
servers, queue files and folders, and monitor direct server-to-server transfers
from one window. Local uploads, downloads, and copies are supported too.

![LinFXP with two file panes and a transfer queue](screenshots/Screenshot.png)

Saved connections, keyring-backed credentials, resumable transfers, and
per-file queue controls make repeated transfers straightforward. Compare the
two displayed listings by filename, or right-click for transfer and browsing
actions.

Server-to-server transfers require SSH access, Python 3, and an OpenSSH client
on the destination, which must be able to reach the source's SFTP service.
These transfers continue after closing LinFXP. Transfers involving your local
computer require only SFTP on the remote server; keep the desktop app open.
Existing destination files are never overwritten.

## Using the file panes

- Choose **Manage connections…** in either dropdown to add or edit a server.
  Selecting **This computer** opens your home folder immediately. When you
  restart LinFXP, local panes reopen their last folder.
- Right-click a file list and toggle **Show hidden files** to see names that
  start with a dot. Each pane remembers its setting. Copying a folder still
  includes hidden files inside it.
- Open a folder on each side. Right-click files or folders in either pane and
  choose **Queue selected** to copy them to the opposite pane. You can queue
  both directions before clicking **Start queue**.
- To reuse a pair, click **Sessions…**, enter a name, and click **Save current**.
  **Open session** reconnects both panes and opens their saved folders. It
  leaves the transfer queue unchanged. Sessions reference existing connections
  and store no additional credentials.
- Drag a column divider to resize it or double-click to fit its contents.
  Right-click a header and choose **Reset automatic widths** to give spare
  space back to filenames. Hover over a shortened filename to read it in full.
- Open **Settings** and choose a theme to preview it across both panes and
  the queue. **Save** keeps the theme and **Cancel** restores the previous one.
  Alongside **System**, **Light**, and **Dark**, you can choose from
  [eight colour schemes](screenshots/Themes.png) inspired by DeskMD.
- Enable **Shorten long filenames in the middle** in **Settings** to see both ends of a long
  name in the file panes and transfer queue, such as `Backup_…_2026.zip`.
  This display option is off by default.

## Install

### Debian, Ubuntu, and Fedora (`.deb` / `.rpm`)

Download the latest `.deb` or `.rpm` package (and `SHA256SUMS.txt`) from the
[GitHub Releases](https://github.com/rabfulton/LinFXP/releases) page:

```sh
# Debian 13+ / Ubuntu 26.04+ (requires libssh 0.11+)
sudo apt install ./linfxp_*.deb

# Fedora / RPM-based distributions
sudo dnf install ./linfxp-*.rpm
```

### Arch-based distributions (AUR)

Install [`linfxp-git`](https://aur.archlinux.org/packages/linfxp-git) from the
AUR using your preferred AUR helper:

```sh
yay -S linfxp-git
# or: paru -S linfxp-git
```

Remembering passwords requires a desktop Secret Service keyring. Without one,
uncheck **Remember secret** to keep credentials for the current session only.

## Build

Install a C++20 compiler, CMake 3.20+, pkg-config, and the development packages
for Qt 6 (Widgets and Concurrent), libssh 0.11+, and libsecret.

```sh
git clone https://github.com/rabfulton/LinFXP.git
cd LinFXP
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build --parallel
./build/linfxp
```

Optional system installation:

```sh
sudo cmake --install build --prefix /usr/local
```

For a local pacman-managed build on Arch-based systems, use `./install.sh`
instead. It builds and tests a fresh package, then asks for sudo authentication
and installation confirmation. Run it again after source changes to upgrade.
Build dependencies, including Python 3 and Paramiko for tests, must be installed.
Run the script as your normal user, not with sudo.

To build and run tests, also install Qt 6 Test, Python 3, and Paramiko:

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Licence

[MIT](LICENSE).

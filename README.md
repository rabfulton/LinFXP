# LinFXP

LinFXP is a native Qt file transfer client for Linux. Compare folders side by
side and copy files directly between Linux servers without routing them
through your desktop.

## Features

- **File list diff** highlights file and folder names that appear in only one pane.
- **Session manager** saves and reopens both connections and their folders
  as a named session.
- **File management** lets you create folders, rename items and confirm
  permanent deletions on local and remote systems.
- **Two-way queue** lets you add files and folders from either pane to the
  same transfer queue.
- **Direct server-to-server transfers** keep running after you close LinFXP.
- **Local transfers** include SFTP uploads and downloads as well as copies
  between local folders.
- **Transfer controls** let you track individual files, remove queued items
  and resume interrupted transfers.
- **Saved connections** can use your desktop keyring to store credentials.
  Choose **Test** in the connection editor to check SSH login and SFTP access
  before saving. LinFXP disconnects immediately and shows the result.

![LinFXP file list diff with Design and highlights.mp4 on the left, Documents and notes.txt on the right, and the transfer queue below](screenshots/Screenshot.png)

*The amber rows show names unique to each side. Compare matches visible names
exactly, including case, without reading file contents or scanning subfolders.*

## Transfer requirements

For direct transfers, the destination server needs SSH access, Python 3 and
an OpenSSH client. It must be able to reach the source server over SFTP.

Uploads and downloads require only SFTP on the remote server. Keep LinFXP
open for transfers involving your computer. LinFXP never overwrites existing
destination files.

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

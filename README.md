# clock-c

Time management app built with GTK4 and SQLite3.

## To build

Install sqlite3 dev headers, then run `make run`:

- **Fedora**: `sudo dnf install sqlite-devel`
- **Debian/Ubuntu**: `sudo apt install libsqlite3-dev`
- **macOS**: `brew install sqlite3 gtk4 pkg-config`
- **Windows (MSYS2 UCRT64)**: `pacman -S mingw-w64-ucrt-x86_64-{gcc,gtk4,sqlite3,pkg-config}` then `make PLATFORM=windows`

### developing applications that interact with Linux input devices
sudo dnf install libevdev-devel

# 🖼️ PhotoCollage

A simple Windows command-line tool that turns a folder of images (`.jpg`, `.jpeg`, `.png`, `.bmp`) into a single photo grid/collage.

## 🚀 Quick Start

```cmd
PhotoCollage.cmd -InputFolder "C:\Photos" -OutputFile "C:\Photos\collage.jpg"
```

Customize the grid size or JPEG quality:

```cmd
PhotoCollage.cmd -InputFolder "C:\Photos" -OutputFile "C:\Photos\collage.jpg" -Cols 6 -MaxImages 36 -JpegQuality 85
```

## 💡 Good to Know

- Uses the first image's dimensions as the cell size and scales each image into the grid (without cropping).
- Skips unreadable/corrupt files automatically and writes safely via a temporary file so a failed run never overwrites an existing collage.
- Run `PhotoCollage.exe --tray` to edit saved defaults in a simple settings window, or `--help` to see all options.
- **Safety:** Runs as your normal user with no administrator privileges required; enforces a canvas megapixel cap (`-MaxCanvasMegapixels`, default `100`) to avoid runaway memory usage.

## 🛠️ Build & Developer Docs

Build with the built-in .NET Framework compiler:

```cmd
BuildPhotoCollage.cmd
```

For persistent `--ini` profiles, tray/Startup options, and full parameter details, see **[DEVELOPER.md](DEVELOPER.md)**.

# oki

A small terminal text editor written in C, in the spirit of `nano`, with tabs, a file tree, project search and
syntax highlighting. It uses no external library.

## Installation

### Arch Linux

Download the `.pkg.tar.zst` paquage from the [Release](https://github.com/AValzzzz/oki/releases).
Then install it with `pacman` :
```bash
sudo pacman -U {.pkg.tar.zst} file
```

### Other distro
Make sure you have gcc and make installed
```bash
git clone [https://github.com/AValzzzz/oki.git](https://github.com/AValzzzz/oki.git)
cd oki
make
chmod +x oki
sudo mv oki /usr/local/bin/ # You can also put it in ~/.local/bin/
```

The default colors are inspired by the VSCode theme
[Theme](https://marketplace.visualstudio.com/items?itemName=tal7aouy.theme) by Mhammed Talhaouy (MIT).

## License

[Apache License 2.0](LICENSE). Copyright 2026 AValzzzz

# oki

A small terminal text editor written in C, in the spirit of `nano`, with tabs, a file tree, project search and
syntax highlighting. It uses no external library.

## Run it

You need Linux, `make` and a C compiler (`gcc` or `clang`).

```sh
git clone https://github.com/AValzzzz/Moth.git oki
cd oki
make
./oki [file or folder...]
```

`make clean` removes the object files, `make re` rebuilds everything.

Press `Ctrl+P` in the editor to see every command with its shortcut, `Ctrl+S` to save and `Ctrl+Q` to quit.

The terminal should support truecolor and use a [Nerd Font](https://www.nerdfonts.com) for the icons (or set
`icons = false`). The `Ctrl+Shift` shortcuts need the kitty keyboard protocol (Alacritty, kitty, WezTerm, foot...).

## How it works

- The file is kept in memory as an array of lines. Every change goes into a history, which gives undo and redo.
- The terminal is put in raw mode: oki reads each key itself, runs the matching action, then redraws the screen in
  one write.
- Listing, creating and moving files is done by running `find`, `mkdir` and `mv` in child processes.
- The settings (keys, colors, languages) are in `~/.config/oki/config`, created at the first start with an
  explanation of each option.
- When you save a C, Java or OCaml file, oki adds the missing imports, removes the unused ones (C and Java) and
  formats the code. Formatters are small plugins in `~/.local/share/oki/plugins`: a `plugin.conf` file (`name`,
  `languages`, `format`) and a program that reads the code and writes it back formatted, for example by calling
  `clang-format` or `ocamlformat`. C and Java have a simple built-in formatter when there is no plugin.

The default colors are inspired by the VSCode theme
[Theme](https://marketplace.visualstudio.com/items?itemName=tal7aouy.theme) by Mhammed Talhaouy (MIT).

## License

[Apache License 2.0](LICENSE). Copyright 2026 AValzzzz

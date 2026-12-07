# wv(wave-viewer)

`wv(wave-viewer)` is a small terminal program that displays raw waveform data. It reads unsigned 8‑bit or signed 16‑bit little‑endian samples from a file or standard input and provides simple interactive controls to inspect the data.

## Build

Use the bundled `Makefile`.

```sh
$ make
$ sudo make install  # optional
```

## Usage

```sh
$ wv filename
```

Passing `-` instead of a file name makes the program read from standard input.

### Options

* `-b`, `--bit` – sample width: `8` (unsigned) or `16` (signed little endian, default)
* `-c`, `--channels` – number of interleaved channels in the input (default `1`)
* `--ch` – channel to display, counted from `0` (default `0`)
* `-r`, `--rate` – sample rate in Hz, used to convert `--keep` into samples (default `48000`)
* `-k`, `--keep` – keep only the latest N seconds in memory (default `0`, keep everything)

Without `--keep`, an endless stream makes the application keep allocating memory until it is terminated. Set `--keep` when viewing a live stream.

### Live input from PipeWire

`pw-record` writes raw samples to standard output when given `-` as the file name:

```sh
$ pw-record --format s16 --rate 48000 --channels 1 - | wv -k 60 -
```

For a stereo source, pass the channel count and pick the channel to display:

```sh
$ pw-record --format s16 --rate 48000 --channels 2 - | wv -c 2 --ch 1 -r 48000 -k 60 -
```

Use `pw-record --target <node>` to choose the source (`wpctl status` lists the nodes). To view what is being played on an output, capture the sink:

```sh
$ pw-record -P '{ stream.capture.sink=true }' --target <sink-node-name> --format s16 --channels 1 - | wv -k 60 -
```

### Controls

* `h`, `l` – pan waveform left or right
* `i`, `o` – zoom in/out on the time axis
* `I`, `O` – zoom in/out on the amplitude axis
* `p` – pause/resume taking in new data (input read while paused is discarded)
* `q`, `Ctrl-C` – quit

The display follows terminal resizes.

## Third‑party code

The following source files were copied from other open‑source projects and remain under their respective MIT licenses:

* `argparse.hpp` &ndash; from [p-ranav/argparse](https://github.com/p-ranav/argparse).
* `termbox2.h` &ndash; v2.7.0 from [termbox/termbox2](https://github.com/termbox/termbox2).

Refer to the comments in each file for details.

## License

This project is distributed under the MIT License. See [LICENSE.md](LICENSE.md) for the full license text.

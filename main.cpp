#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <limits.h>
#include <chrono>
#include <queue>
#include <thread>
#include <atomic>
#include "canvas.h"
#include "block.h"
#include "track.h"
#include "termbox2.h"
#include "draw.h"
#include "argparse.hpp"


// Read frames of `channels` interleaved samples and keep only channel `ch`.
// Samples are stored as unsigned 8 bit (128 = zero) regardless of input width.
// Runs in its own thread and never touches the terminal: it only appends to
// the track and raises `dirty` so that the main loop redraws.
void read_wav(FILE *fd, Track *track, uint32_t buf_len, std::atomic<bool> &doread, std::atomic<bool> &dirty, int bit, int channels, int ch) {
    int sample_size = bit / 8;
    size_t frame_size = (size_t)sample_size * channels;
    uint8_t *raw = (uint8_t *)malloc(frame_size * buf_len);
    while (true) {
        size_t ret = fread(raw, frame_size, buf_len, fd);
        if (ret > 0 && doread) {
            uint8_t *buf = (uint8_t *)malloc(ret);
            for (size_t i = 0; i < ret; i++) {
                uint8_t *p = raw + i * frame_size + ch * sample_size;
                if (bit == 16) {
                    int16_t v;
                    memcpy(&v, p, sizeof(v));
                    buf[i] = (uint8_t)((v >> 8) + 128);
                } else {
                    buf[i] = *p;
                }
            }
            Block *block = new Block(buf, ret);
            track->append_block(block);
            dirty = true;
        }
        if (ret < buf_len) {
            break;
        }
    }
    free(raw);
}

// Returns false when the user asked to quit.
bool handle_key(const struct tb_event &ev, Draw *draw, std::atomic<bool> &doread) {
    if (ev.key == TB_KEY_CTRL_C)
        return false;
    switch (ev.ch) {
        case 'q':
            return false;
        case 'i':
            draw->zoomx(1);
            break;
        case 'o':
            draw->zoomx(-1);
            break;
        case 'l':   // pan right
            draw->pan(1);
            break;
        case 'h':
            draw->pan(-1);
            break;
        case 'I':   // zoom vertically
            draw->zoomy(1);
            break;
        case 'O':
            draw->zoomy(-1);
            break;
        case 'p':   // pause
            doread = !doread;
            break;
        default:
            break;
    }
    return true;
}


int main(int argc, char **argv) {
    setbuf(stdout, NULL);
    argparse::ArgumentParser arg("wave view");
    arg.add_argument("-b", "--bit")
        .default_value(16)
        .action([](const std::string& value) {return std::stoi(value); })
        .help("sample width: 8 (unsigned) or 16 (signed little endian)");
    arg.add_argument("-c", "--channels")
        .default_value(1)
        .action([](const std::string& value) {return std::stoi(value); })
        .help("number of interleaved channels in the input");
    arg.add_argument("--ch")
        .default_value(0)
        .action([](const std::string& value) {return std::stoi(value); })
        .help("channel to display (0-based)");
    arg.add_argument("-r", "--rate")
        .default_value(48000)
        .action([](const std::string& value) {return std::stoi(value); })
        .help("sample rate in Hz (used by --keep)");
    arg.add_argument("-k", "--keep")
        .default_value(0.0)
        .action([](const std::string& value) {return std::stod(value); })
        .help("keep only the latest N seconds in memory (0 = keep everything)");
    arg.add_argument("fname")
        .required()
        .help("file name");

    if (argc == 1) {
        std::cout << arg;
        return 0;
    }

    try {
        arg.parse_args(argc, argv);
    } catch (const std::exception &e) {
        std::cerr << e.what() << std::endl;
        std::cout << arg;
        return 1;
    }

    std::string fname = arg.get<std::string>("fname");
    int bit = arg.get<int>("--bit");
    int channels = arg.get<int>("--channels");
    int ch = arg.get<int>("--ch");
    int rate = arg.get<int>("--rate");
    double keep = arg.get<double>("--keep");

    if (bit != 8 && bit != 16) {
        std::cerr << "Invalid bit depth: " << bit << ". Use 8 or 16." << std::endl;
        return 1;
    }
    if (channels < 1) {
        std::cerr << "Invalid number of channels: " << channels << std::endl;
        return 1;
    }
    if (ch < 0 || ch >= channels) {
        std::cerr << "Invalid channel: " << ch << ". Use 0 to " << channels - 1 << "." << std::endl;
        return 1;
    }
    if (rate < 1) {
        std::cerr << "Invalid sample rate: " << rate << std::endl;
        return 1;
    }
    if (keep < 0) {
        std::cerr << "Invalid keep duration: " << keep << std::endl;
        return 1;
    }

    FILE *fd;
    if (fname == "-") {
        fd = stdin;
    } else {
        fd = fopen((char *)fname.c_str(), "rb");
    }
    if (fd == NULL) {
        perror(fname.c_str());
        return 1;
    }

    int rv = tb_init();
    if (rv != TB_OK) {
        std::cerr << "Failed to initialize terminal: " << tb_strerror(rv) << std::endl;
        return 1;
    }
    Track track((uint64_t)(keep * rate));
    Draw draw(&track, tb_width(), tb_height());

    std::atomic<bool> doread(true);
    std::atomic<bool> dirty(true);
    uint32_t buf_len = 1<<14;    // trade off between effiency and wave update rate
    std::thread reader(read_wav, fd, &track, buf_len, std::ref(doread), std::ref(dirty), bit, channels, ch);
    reader.detach();    // may block in fread forever; the process exits without joining

    // All termbox calls stay on this thread: termbox2 is not thread safe and
    // reallocates its cell buffers on resize while polling events.
    const int frame_ms = 30;
    bool running = true;
    while (running) {
        struct tb_event ev;
        rv = tb_peek_event(&ev, frame_ms);
        if (rv == TB_OK) {
            if (ev.type == TB_EVENT_KEY) {
                running = handle_key(ev, &draw, doread);
            } else if (ev.type == TB_EVENT_RESIZE) {
                draw.resize(ev.w, ev.h);
            }
            dirty = true;
        }
        if (running && dirty.exchange(false)) {
            draw.dodraw();
        }
    }

    tb_shutdown();
    exit(0);    // skip destructors: the detached reader may still use the track
}

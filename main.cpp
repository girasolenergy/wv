#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <limits.h>
#include <chrono>
#include <queue>
#include <thread>
#include "canvas.h"
#include "block.h"
#include "track.h"
#include "termbox/termbox.h"
#include "draw.h"
#include "argparse.hpp"


// Read frames of `channels` interleaved samples and keep only channel `ch`.
// Samples are stored as unsigned 8 bit (128 = zero) regardless of input width.
void read_wav(FILE *fd, Draw *draw, Track *track, uint32_t buf_len, bool &doread, int bit, int channels, int ch) {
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
            draw->dodraw();
        }
        if (ret < buf_len) {
            break;
        }
    }
    free(raw);
}

void read_key(Draw *draw, bool &doread) {
    while (true) {
        struct tb_event ev;
        int ret = tb_poll_event(&ev);
        if (ret == TB_EVENT_KEY) {
            uint32_t key = ev.ch;
 
            switch (key) {
                case 'q':
                    tb_shutdown();
                    exit(0);
                    break;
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
            draw->dodraw();
        }
    }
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

    tb_init();
    tb_select_input_mode(TB_INPUT_CURRENT);
    int win_w = tb_width();
    int win_h = tb_height();
    Track track((uint64_t)(keep * rate));
	Canvas canvas(win_w * 2, win_h * 4);
    Draw draw(&canvas, &track);

    bool doread = true;
    uint32_t buf_len = 1<<14;    // trade off between effiency and wave update rate
    std::thread th1(read_wav, fd, &draw, &track, buf_len, std::ref(doread), bit, channels, ch);
    std::thread th2(read_key, &draw, std::ref(doread));
    
	while (true) {
        sleep(1);
    }

    th1.join();
    th2.join();

    return 0;
}

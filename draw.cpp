#include "draw.h"
#include <limits.h>

Draw::Draw(Track *track, int cols, int rows) {
    this->track = track;
    canvas = NULL;
    min = NULL;
    max = NULL;
    start = 0;
    ppp = 4096*8;
    vscale = 1;
    num_pixel = 0;
    last_dropped = 0;
    resize(cols, rows);
}

Draw::~Draw(void) {
    delete canvas;
    free(min);
    free(max);
}

// Each cell holds a 2x4 braille dot matrix.
void Draw::resize(int cols, int rows) {
    std::lock_guard<std::mutex> lock(mutex);
    cols = std::max(cols, 1);
    rows = std::max(rows, 1);
    delete canvas;
    free(min);
    free(max);
    canvas = new Canvas(cols * 2, rows * 4);
    pan_step = std::max(canvas->width * 0.1, 1.0);
    min = (uint8_t *)calloc(canvas->width, sizeof(uint8_t));
    max = (uint8_t *)calloc(canvas->width, sizeof(uint8_t));
}

void Draw::dodraw(void) {
    mutex.lock();
    tb_clear();
    canvas->clear();
    // keep the view on the same data when old samples have been discarded
    uint64_t dropped = track->get_dropped();
    uint64_t shift = dropped - last_dropped;
    last_dropped = dropped;
    start = (start > shift) ? start - shift : 0;
    num_pixel = track->get_disp_data(start, ppp, canvas->width, min, max);
    int height = canvas->height;
    for (int i = 0; i < num_pixel; i++) {
        int _min = (min[i] - 128) * vscale + height / 2;
        int _max = (max[i] - 128) * vscale + height / 2;
        for (int y = _min; y <= _max; y++) { // should use <= here otherwise missing points
            int _y = height - y;
            _y = std::min(_y, height-1);
            _y = std::max(_y, 0);
            canvas->set(i, _y);
        }
	}
	canvas->draw();
    tb_present();
    mutex.unlock();
}

void Draw::pan(int direction) {
    uint64_t step = (uint64_t)this->pan_step * this->ppp;
    if (direction == 1) {
        if ((uint64_t)this->start + step > INT_MAX)
            return;
        this->start += step;
    } else if (direction == -1) {
        this->start = (this->start > step) ? this->start - step : 0;
    }
}

void Draw::zoomx(int direction) {
    if (direction == 1) {   // zoom in
        if (ppp / 2 < 1)
            return;
        if (this->num_pixel >= this->canvas->width)
            this->start += (this->num_pixel * 0.5 /2) * this->ppp;
        this->ppp *= 0.5;
    } else if (direction == -1) {   // zoom out
        if (ppp >= INT_MAX / 2)
            return;
        ppp *= 2;
        double step = (canvas->width * 0.5 / 2) * (double)ppp;
        start = (start > step) ? (uint32_t)(start - step) : 0;
    }
}


void Draw::zoomy(int direction) {
    if (direction == 1)
        vscale *= 1.2;
    else if (direction == -1)
        vscale /= 1.2;
}

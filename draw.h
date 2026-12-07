#ifndef __DRAW_H__
#define __DRAW_H__

#include <mutex>
#include "canvas.h"
#include "track.h"
#include "termbox2.h"

class Draw {
    public:
        // cols, rows: terminal size in cells
        Draw(Track *track, int cols, int rows);
        ~Draw(void);
        void resize(int cols, int rows);
        void dodraw(void);
        void pan(int);
        void zoomx(int);
        void zoomy(int);
        Canvas *canvas;
        Track *track;
        uint32_t start, ppp, pan_step;
        float vscale;
        uint32_t num_pixel;
        uint64_t last_dropped;
        uint8_t *min;
        uint8_t *max;
        std::mutex mutex;
};


#endif

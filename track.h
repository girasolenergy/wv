#ifndef __TRACK_H__
#define __TRACK_H__

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <iostream>
#include <math.h>
#include <deque>
#include <algorithm>
#include <mutex>
#include "block.h"


class Track {
    public:
        // max_len: number of samples to keep (0 = unlimited). When exceeded,
        // the oldest blocks are discarded.
        Track(uint64_t max_len=0);
        ~Track(void);
        int append_block(Block *block);
        uint32_t get_len(void);
        uint64_t get_dropped(void);
        uint32_t get_disp_data(uint32_t start_sample_idx, uint32_t sample_per_pixel, uint32_t num_pixel, uint8_t *min, uint8_t *max);

    private:
        // the following require mutex to be held by the caller
        int get_blkadd_from_idx(uint32_t idx, uint32_t &blk_idx, uint32_t &blk_sample_idx);
        Block* block_advance(uint32_t &blk_idx, uint32_t &blk_sample_idx, uint32_t num_sample);
        void get_range_minmax(uint32_t &blk_idx, uint32_t &blk_sample_idx, uint32_t num_sample, uint8_t &min, uint8_t &max);

        std::deque<Block *> blocks;
        std::mutex mutex;
        uint32_t len;
        uint64_t max_len;
        uint64_t dropped;   // total number of samples discarded so far
};

#endif

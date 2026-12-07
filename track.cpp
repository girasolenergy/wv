#include "track.h"

Track::Track(uint64_t max_len) {
    len = 0;
    dropped = 0;
    this->max_len = max_len;
}

Track::~Track(void) {
    for (Block *blk : blocks)
        delete blk;
}

int Track::append_block(Block *block) {
    std::lock_guard<std::mutex> lock(mutex);
    len += block->len;
    blocks.push_back(block);
    // drop whole blocks from the head while the rest still covers max_len
    while (max_len > 0 && blocks.size() > 1 && len - blocks.front()->len >= max_len) {
        Block *old = blocks.front();
        blocks.pop_front();
        len -= old->len;
        dropped += old->len;
        delete old;
    }

    return 0;
}

uint32_t Track::get_len(void) {
    std::lock_guard<std::mutex> lock(mutex);
    return len;
}

uint64_t Track::get_dropped(void) {
    std::lock_guard<std::mutex> lock(mutex);
    return dropped;
}

int Track::get_blkadd_from_idx(uint32_t idx, uint32_t &blk_idx, uint32_t &blk_sample_idx) {
    if (idx >= len)
        return -1;
    blk_idx = 0;
    while (idx >= blocks[blk_idx]->len) {
        idx -= blocks[blk_idx]->len;
        blk_idx++;
    }
    blk_sample_idx = idx;
    return 0;
}

Block* Track::block_advance(uint32_t &blk_idx, uint32_t &blk_sample_idx, uint32_t num_sample) {
    Block *blk = blocks[blk_idx];
    while (num_sample > 0) {
        if (blk_sample_idx + num_sample < blk->len) {
            blk_sample_idx += num_sample;
            break;
        } else {
            num_sample -= blk->len - blk_sample_idx;
            blk_idx++;
            if (blk_idx >= blocks.size())
                return NULL;
            blk = blocks[blk_idx];
            blk_sample_idx = 0;
        }
    }
    return blk;
}

void Track::get_range_minmax(uint32_t &blk_idx, uint32_t &blk_sample_idx, uint32_t num_sample, uint8_t &min, uint8_t &max) {
    uint8_t _min = 255;
    uint8_t _max = 0;
    Block *blk = blocks[blk_idx];
    uint32_t _mask = blk->bin_size - 1;
    // ahead of bin boundary, iterate slowly
    uint32_t num_slow_sample = (blk->bin_size - blk_sample_idx) & _mask;
    num_slow_sample = std::min(num_slow_sample, num_sample);
    num_slow_sample = std::min(num_slow_sample, blk->len - blk_sample_idx); // this is less likely to happen? no!
    for (int i = blk_sample_idx; i < blk_sample_idx + num_slow_sample; i++) {
        _min = std::min(_min, blk->buff[i]);
        _max = std::max(_max, blk->buff[i]);
    }
    num_sample -= num_slow_sample;
    blk = block_advance(blk_idx, blk_sample_idx, num_slow_sample);
    // fast lookup
    while (blk && num_sample > blk->bin_size) {
        uint32_t num_bin = num_sample / blk->bin_size;
        uint32_t num_bin_blk = ceil((float)blk->len / blk->bin_size);
        uint32_t bin_idx = blk_sample_idx / blk->bin_size;
        uint32_t num_bin_lft = num_bin_blk -  bin_idx;
        num_bin = std::min(num_bin, num_bin_lft);
        for (int i = bin_idx; i < bin_idx + num_bin; i++) {
            _min = std::min(_min, blk->min[i]);
            _max = std::max(_max, blk->max[i]);
        }
        uint32_t num_fast_sample = num_bin * blk->bin_size;
        num_sample -= num_fast_sample;
        blk = block_advance(blk_idx, blk_sample_idx, num_fast_sample);
    }
    // behind bin boundary, iterate slowly
    while (blk && num_sample > 0) {
        uint32_t num_sample_blk = std::min(num_sample, blk->len - blk_sample_idx);
        for (int i = blk_sample_idx; i < blk_sample_idx + num_sample_blk; i++) {
            _min = std::min(_min, blk->buff[i]);
            _max = std::max(_max, blk->buff[i]);
        }
        num_sample -= num_sample_blk;
        blk = block_advance(blk_idx, blk_sample_idx, num_sample_blk);
    }
    min = _min;
    max = _max;
}

uint32_t Track::get_disp_data(uint32_t start_sample_idx, uint32_t sample_per_pixel, uint32_t num_pixel, uint8_t *min, uint8_t *max) {
    std::lock_guard<std::mutex> lock(mutex);
    uint32_t blk_idx, blk_sample_idx;
    int ret = get_blkadd_from_idx(start_sample_idx, blk_idx, blk_sample_idx);
    if (ret == -1)
        return 0;
    int x;
    for (x = 0; x < num_pixel; x++) {
        if (blk_idx >= blocks.size())
            break;
        get_range_minmax(blk_idx, blk_sample_idx, sample_per_pixel, min[x], max[x]);
        
    }
    return x;
}

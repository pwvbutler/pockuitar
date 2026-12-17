#include "hw/i2s.h"

#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "i2s.pio.h"

void I2sOut::init(uint data_pin, uint bit_clock_pin, int sample_rate) {
    sm_ = static_cast<uint>(pio_claim_unused_sm(pio_, true));
    const uint offset = pio_add_program(pio_, &i2s_out_program);
    i2s_out_program_init(pio_, sm_, offset, data_pin, bit_clock_pin);
    pio_sm_set_clkdiv(pio_, sm_, static_cast<float>(clock_get_hz(clk_sys)) / (64.0f * sample_rate));

    for (int& channel : channels_) {
        channel = dma_claim_unused_channel(true);
    }
    for (int i = 0; i < 2; ++i) {
        dma_channel_config config = dma_channel_get_default_config(channels_[i]);
        channel_config_set_transfer_data_size(&config, DMA_SIZE_32);
        channel_config_set_read_increment(&config, true);
        channel_config_set_write_increment(&config, false);
        channel_config_set_ring(&config, false, I2S_BUFFER_BITS);
        channel_config_set_dreq(&config, pio_get_dreq(pio_, sm_, true));
        channel_config_set_chain_to(&config, channels_[1 - i]);
        dma_channel_configure(channels_[i], &config, &pio_->txf[sm_], buffers_[i], I2S_BLOCK, false);
    }
}

void I2sOut::start() {
    next_ = 0;
    dma_channel_start(channels_[0]);
    pio_sm_set_enabled(pio_, sm_, true);
}

uint32_t* I2sOut::wait() {
    const uint32_t first = 1u << channels_[0];
    const uint32_t both = first | (1u << channels_[1]);
    // The raw interrupt flags are set as channels finish, with no handler needed.
    // Both being set means filling fell behind, so which buffer is playing is
    // unknown. Start again from the next one to finish.
    if ((dma_hw->intr & both) == both) {
        dma_hw->intr = both;
    }
    while (!(dma_hw->intr & both)) {
        tight_loop_contents();
    }
    const int done = (dma_hw->intr & first) != 0 ? 0 : 1;
    dma_hw->intr = 1u << channels_[done];
    next_ = 1 - done;
    return buffers_[done];
}

bool I2sOut::late() const {
    return (dma_hw->intr & (1u << channels_[next_])) != 0;
}

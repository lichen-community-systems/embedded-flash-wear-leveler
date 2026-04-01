#include "daisy_seed.h"

using namespace daisy;

class LED {
public:
    bool state = false;
    DaisySeed hw;

    void init(DaisySeed hw) {
        this->hw = hw;
    }

    void set(bool state) {
        if (this->state == state) {
            return;
        }

        this->state = state;

        hw.SetLed(state);
    }

    void toggle() {
        state = !state;
        set(state);
    }
};

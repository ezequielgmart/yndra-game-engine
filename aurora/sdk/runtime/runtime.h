#pragma once

#include "clock/clock.h"
#include "clock/time.h"

namespace aurora {
    class IRenderer;   // now aurora::IRenderer
    class IInput;
    class Scene;

    // Owns the main loop. Drives any Scene generically: pump input, update,
    // render, present. It knows NOTHING about brick_breakers.
    class Runtime {
    public:
        Runtime(IRenderer* renderer, IInput* input);
        ~Runtime();
        void run(Scene& scene);   // blocks until the user quits


    private:
        IRenderer* renderer_;
        IInput*    input_;
        Clock      clock_;         // measures real time between frames
        Time       time_;          // per-frame state exposed to gameplay

    };
}
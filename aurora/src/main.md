// #include "gameloop/game.h"
// #include "render/SDLRenderer.h"
// #include "input/SDLInput.h"   // <-- ADD

// // main loop (en Game::runEngine)
// //   │
// //   ├─ 1. renderer_->pumpEvents(...)  ← One single SDL_PollEvent per frame
// //   │        ├─ SDL_QUIT       → returns false (close)
// //   │        ├─ SDL_KEYDOWN    → input_.onKeyDown(scancode)
// //   │        └─ SDL_KEYUP      → input_.onKeyUp(scancode)
// //   │
// //   ├─ 2. update()
// //   │        └─ obj->onUpdate()  → get input_.isKeyDown(Key::Left)
// //   │
// //   └─ 3. endFrame()
// // SDL expects this exact signature on Windows (argc/argv required),
// // so that SDL2main can call it through the SDL_main entry point.


// int main(int argc, char* argv[]) {
//     (void)argc;
//     (void)argv;

//     const int WIDTH = 800, HEIGHT = 600;

//     SDLRenderer renderer;
//     if (!renderer.init("Aurora engine", WIDTH, HEIGHT))
//         return 1;

//     aurora::SDLInput input;                              // <-- concrete input backend
//     aurora::Game game{HEIGHT, WIDTH, &renderer, &input}; // pass it to the game
//     game.runEngine();

//     renderer.shutdown();
//     return 0;
// }
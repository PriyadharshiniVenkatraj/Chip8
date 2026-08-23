#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>

#include <SDL2/SDL.h>

/* =========================
   CHIP-8 STRUCTURE
   ========================= */

struct chip8structure {
    uint8_t memory[4096];

    uint16_t PC;
    uint16_t I;

    uint8_t Timer;
    uint8_t sound;

    uint16_t stack[16];
    uint8_t sp;

    uint8_t V[16];

    uint8_t display[64 * 32];
};

struct chip8structure *c8;


/* =========================
   CHIP-8 FONT
   ========================= */

const uint8_t font[80] = {
    0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
    0x20, 0x60, 0x20, 0x20, 0x70, // 1
    0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
    0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
    0x90, 0x90, 0xF0, 0x10, 0x10, // 4
    0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
    0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
    0xF0, 0x10, 0x20, 0x40, 0x40, // 7
    0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
    0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
    0xF0, 0x90, 0xF0, 0x90, 0x90, // A
    0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
    0xF0, 0x80, 0x80, 0x80, 0xF0, // C
    0xE0, 0x90, 0x90, 0x90, 0xE0, // D
    0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
    0xF0, 0x80, 0xF0, 0x80, 0x80  // F
};


/* =========================
   KEYBOARD MAPPING
   ========================= */

/*
CHIP-8 keypad:

1 2 3 C
4 5 6 D
7 8 9 E
A 0 B F

PC keyboard:

1 2 3 4
Q W E R
A S D F
Z X C V
*/

const SDL_Keycode keyMap[16] = {
    SDLK_1, SDLK_2, SDLK_3, SDLK_4,
    SDLK_q, SDLK_w, SDLK_e, SDLK_r,
    SDLK_a, SDLK_s, SDLK_d, SDLK_f,
    SDLK_z, SDLK_x, SDLK_c, SDLK_v
};

uint8_t keyState[16] = {0};


/* =========================
   LOAD FONT
   ========================= */

void fontspace(struct chip8structure *c8)
{
    /*
       Font is usually stored starting at 0x50.
    */
    memcpy(&c8->memory[0x50], font, sizeof(font));
}


/* =========================
   INITIALIZE CHIP-8
   ========================= */

void Initialize(struct chip8structure *c8)
{
    memset(c8->memory, 0, sizeof(c8->memory));
    memset(c8->V, 0, sizeof(c8->V));
    memset(c8->stack, 0, sizeof(c8->stack));
    memset(c8->display, 0, sizeof(c8->display));

    c8->PC = 0x200;
    c8->I = 0;

    c8->Timer = 0;
    c8->sound = 0;

    c8->sp = 0;

    fontspace(c8);

    memset(keyState, 0, sizeof(keyState));
}


/* =========================
   LOAD ROM
   ========================= */

int loadROM(const char *filename)
{
    FILE *file = fopen(filename, "rb");

    if (file == NULL) {
        printf("Error: ROM could not be opened.\n");
        return 0;
    }

    printf("ROM opened: %s\n", filename);

    size_t size = fread(
        &c8->memory[0x200],
        1,
        sizeof(c8->memory) - 0x200,
        file
    );

    fclose(file);

    printf("ROM size: %zu bytes\n", size);

    return 1;
}


/* =========================
   FIND CHIP-8 KEY
   ========================= */

int getKeyIndex(SDL_Keycode key)
{
    for (int i = 0; i < 16; i++) {
        if (keyMap[i] == key) {
            return i;
        }
    }

    return -1;
}


/* =========================
   EXECUTE OPCODE
   ========================= */

void executeOpcode(uint16_t opcode)
{
    uint8_t type = (opcode & 0xF000) >> 12;

    uint16_t NNN = opcode & 0x0FFF;
    uint8_t NN = opcode & 0x00FF;
    uint8_t N = opcode & 0x000F;

    uint8_t X = (opcode & 0x0F00) >> 8;
    uint8_t Y = (opcode & 0x00F0) >> 4;


    switch (type)
    {
        /* =========================
           0XXX
           ========================= */

        case 0x0:

            if (opcode == 0x00E0) {

                /* Clear screen */
                memset(c8->display, 0, sizeof(c8->display));
            }

            else if (opcode == 0x00EE) {

                /* Return from subroutine */

                if (c8->sp > 0) {
                    c8->sp--;
                    c8->PC = c8->stack[c8->sp];
                }
            }

            break;


        /* =========================
           1NNN
           Jump
           ========================= */

        case 0x1:

            c8->PC = NNN;

            break;


        /* =========================
           2NNN
           Call subroutine
           ========================= */

        case 0x2:

            if (c8->sp < 16) {

                c8->stack[c8->sp] = c8->PC;
                c8->sp++;

                c8->PC = NNN;
            }

            break;


        /* =========================
           3XNN
           ========================= */

        case 0x3:

            if (c8->V[X] == NN) {
                c8->PC += 2;
            }

            break;


        /* =========================
           4XNN
           ========================= */

        case 0x4:

            if (c8->V[X] != NN) {
                c8->PC += 2;
            }

            break;


        /* =========================
           5XY0
           ========================= */

        case 0x5:

            if (N == 0 && c8->V[X] == c8->V[Y]) {
                c8->PC += 2;
            }

            break;


        /* =========================
           6XNN
           ========================= */

        case 0x6:

            c8->V[X] = NN;

            break;


        /* =========================
           7XNN
           ========================= */

        case 0x7:

            c8->V[X] += NN;

            break;


        /* =========================
           8XYN
           ========================= */

        case 0x8:

            switch (N)
            {

                /* Vx = Vy */
                case 0x0:

                    c8->V[X] = c8->V[Y];

                    break;


                /* Vx = Vx OR Vy */
                case 0x1:

                    c8->V[X] |= c8->V[Y];

                    break;


                /* Vx = Vx AND Vy */
                case 0x2:

                    c8->V[X] &= c8->V[Y];

                    break;


                /* Vx = Vx XOR Vy */
                case 0x3:

                    c8->V[X] ^= c8->V[Y];

                    break;


                /* Vx = Vx + Vy */
                case 0x4:
                {
                    uint16_t result =
                        c8->V[X] + c8->V[Y];

                    c8->V[0xF] =
                        (result > 255) ? 1 : 0;

                    c8->V[X] = result & 0xFF;

                    break;
                }


                /* Vx = Vx - Vy */
                case 0x5:

                    c8->V[0xF] =
                        (c8->V[X] >= c8->V[Y]) ? 1 : 0;

                    c8->V[X] -= c8->V[Y];

                    break;


                /* Vx = Vx >> 1 */
                case 0x6:

                    c8->V[0xF] =
                        c8->V[X] & 0x01;

                    c8->V[X] >>= 1;

                    break;


                /* Vx = Vy - Vx */
                case 0x7:

                    c8->V[0xF] =
                        (c8->V[Y] >= c8->V[X]) ? 1 : 0;

                    c8->V[X] =
                        c8->V[Y] - c8->V[X];

                    break;


                /* Vx = Vx << 1 */
                case 0xE:

                    c8->V[0xF] =
                        (c8->V[X] & 0x80) >> 7;

                    c8->V[X] <<= 1;

                    break;


                default:
                    break;
            }

            break;


        /* =========================
           9XY0
           ========================= */

        case 0x9:

            if (N == 0 && c8->V[X] != c8->V[Y]) {
                c8->PC += 2;
            }

            break;


        /* =========================
           ANNN
           ========================= */

        case 0xA:

            c8->I = NNN;

            break;


        /* =========================
           BNNN
           ========================= */

        case 0xB:

            c8->PC = NNN + c8->V[0];

            break;


        /* =========================
           CXNN
           ========================= */

        case 0xC:

            c8->V[X] =
                (rand() % 256) & NN;

            break;


        /* =========================
           DXYN
           Draw sprite
           ========================= */

        case 0xD:
        {
            uint8_t x = c8->V[X];
            uint8_t y = c8->V[Y];

            c8->V[0xF] = 0;

            for (int row = 0; row < N; row++)
            {
                uint8_t sprite =
                    c8->memory[c8->I + row];

                for (int col = 0; col < 8; col++)
                {
                    uint8_t pixel =
                        (sprite >> (7 - col)) & 1;

                    if (pixel)
                    {
                        int screenX =
                            (x + col) % 64;

                        int screenY =
                            (y + row) % 32;

                        int index =
                            screenY * 64 + screenX;

                        if (c8->display[index] == 1) {
                            c8->V[0xF] = 1;
                        }

                        c8->display[index] ^= 1;
                    }
                }
            }

            break;
        }


        /* =========================
           EX9E / EXA1
           ========================= */

        case 0xE:

            if (NN == 0x9E)
            {
                /*
                   Skip if key in Vx is pressed.
                */

                if (c8->V[X] < 16 &&
                    keyState[c8->V[X]])
                {
                    c8->PC += 2;
                }
            }

            else if (NN == 0xA1)
            {
                /*
                   Skip if key in Vx is NOT pressed.
                */

                if (c8->V[X] >= 16 ||
                    !keyState[c8->V[X]])
                {
                    c8->PC += 2;
                }
            }

            break;


        /* =========================
           FXNN
           ========================= */

        case 0xF:

            switch (NN)
            {

                /* Vx = delay timer */
                case 0x07:

                    c8->V[X] = c8->Timer;

                    break;


                /* Wait for key press */
                case 0x0A:
                {
                    int found = -1;

                    for (int i = 0; i < 16; i++)
                    {
                        if (keyState[i])
                        {
                            found = i;
                            break;
                        }
                    }

                    if (found != -1)
                    {
                        c8->V[X] = found;
                    }
                    else
                    {
                        /*
                           Repeat this instruction
                           until a key is pressed.
                        */
                        c8->PC -= 2;
                    }

                    break;
                }


                /* delay timer = Vx */
                case 0x15:

                    c8->Timer = c8->V[X];

                    break;


                /* sound timer = Vx */
                case 0x18:

                    c8->sound = c8->V[X];

                    break;


                /* I = I + Vx */
                case 0x1E:

                    c8->I += c8->V[X];

                    break;


                /* I = location of sprite */
                case 0x29:

                    c8->I =
                        0x50 + (c8->V[X] * 5);

                    break;


                /* Store BCD */
                case 0x33:

                    c8->memory[c8->I] =
                        c8->V[X] / 100;

                    c8->memory[c8->I + 1] =
                        (c8->V[X] / 10) % 10;

                    c8->memory[c8->I + 2] =
                        c8->V[X] % 10;

                    break;


                /* Store V0 through Vx */
                case 0x55:

                    for (int i = 0; i <= X; i++)
                    {
                        c8->memory[c8->I + i] =
                            c8->V[i];
                    }

                    break;


                /* Load V0 through Vx */
                case 0x65:

                    for (int i = 0; i <= X; i++)
                    {
                        c8->V[i] =
                            c8->memory[c8->I + i];
                    }

                    break;


                default:
                    break;
            }

            break;


        default:

            printf(
                "Unknown opcode: 0x%04X\n",
                opcode
            );

            break;
    }
}


/* =========================
   MAIN
   ========================= */

int main(int argc, char *argv[])
{
    /* Check ROM argument */

    if (argc < 2)
    {
        printf("Usage: %s <ROM>\n", argv[0]);
        return 1;
    }


    /* =========================
       Allocate CHIP-8
       ========================= */

    c8 = malloc(sizeof(struct chip8structure));

    if (c8 == NULL)
    {
        printf("Memory allocation failed.\n");
        return 1;
    }

    printf("Memory allocated successfully.\n");


    /* Initialize CHIP-8 */

    Initialize(c8);


    /* =========================
       Initialize SDL
       ========================= */

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0)
    {
        fprintf(
            stderr,
            "SDL initialization failed: %s\n",
            SDL_GetError()
        );

        free(c8);

        return 1;
    }

    printf("SDL initialized successfully.\n");


    /* =========================
       Load ROM
       ========================= */

    if (!loadROM(argv[1]))
    {
        SDL_Quit();
        free(c8);

        return 1;
    }


    /* =========================
       Create Window
       ========================= */

    SDL_Window *window =
        SDL_CreateWindow(
            "CHIP-8 Emulator",
            SDL_WINDOWPOS_CENTERED,
            SDL_WINDOWPOS_CENTERED,
            640,
            320,
            SDL_WINDOW_SHOWN
        );

    if (window == NULL)
    {
        fprintf(
            stderr,
            "Window creation failed: %s\n",
            SDL_GetError()
        );

        SDL_Quit();
        free(c8);

        return 1;
    }


    /* =========================
       Create Renderer
       ========================= */

    SDL_Renderer *renderer =
        SDL_CreateRenderer(
            window,
            -1,
            SDL_RENDERER_ACCELERATED
        );

    if (renderer == NULL)
    {
        fprintf(
            stderr,
            "Renderer creation failed: %s\n",
            SDL_GetError()
        );

        SDL_DestroyWindow(window);
        SDL_Quit();
        free(c8);

        return 1;
    }


    /* =========================
       Create Texture
       ========================= */

    SDL_Texture *texture =
        SDL_CreateTexture(
            renderer,
            SDL_PIXELFORMAT_ARGB8888,
            SDL_TEXTUREACCESS_STREAMING,
            64,
            32
        );

    if (texture == NULL)
    {
        fprintf(
            stderr,
            "Texture creation failed: %s\n",
            SDL_GetError()
        );

        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        free(c8);

        return 1;
    }


    /* =========================
       Emulator loop
       ========================= */

    int running = 1;

    uint32_t lastTimerTick = SDL_GetTicks();

    while (running)
    {

        /* =========================
           Handle SDL events
           ========================= */

        SDL_Event event;

        while (SDL_PollEvent(&event))
        {

            /* Window close */

            if (event.type == SDL_QUIT)
            {
                running = 0;
            }


            /* Key pressed */

            if (event.type == SDL_KEYDOWN)
            {
                int key =
                    getKeyIndex(
                        event.key.keysym.sym
                    );

                if (key != -1)
                {
                    keyState[key] = 1;

                    printf(
                        "CHIP-8 key pressed: %X\n",
                        key
                    );
                }


                /* Escape closes emulator */

                if (event.key.keysym.sym == SDLK_ESCAPE)
                {
                    running = 0;
                }
            }


            /* Key released */

            if (event.type == SDL_KEYUP)
            {
                int key =
                    getKeyIndex(
                        event.key.keysym.sym
                    );

                if (key != -1)
                {
                    keyState[key] = 0;
                }
            }
        }


        /* =========================
           FETCH
           ========================= */

        uint16_t opcode =
            ((uint16_t)c8->memory[c8->PC] << 8)
            |
            c8->memory[c8->PC + 1];


        /* Debug if needed */

        /*
        printf(
            "PC: %03X Opcode: %04X\n",
            c8->PC,
            opcode
        );
        */


        /* =========================
           Move to next instruction
           ========================= */

        c8->PC += 2;


        /* =========================
           DECODE + EXECUTE
           ========================= */

        executeOpcode(opcode);


        /* =========================
           Update timers at 60Hz
           ========================= */

        uint32_t currentTick =
            SDL_GetTicks();

        if (currentTick - lastTimerTick >= 16)
        {
            if (c8->Timer > 0)
            {
                c8->Timer--;
            }

            if (c8->sound > 0)
            {
                c8->sound--;
            }

            lastTimerTick = currentTick;
        }


        /* =========================
           Convert CHIP-8 display
           to SDL pixels
           ========================= */

        uint32_t pixels[64 * 32];

        for (int y = 0; y < 32; y++)
        {
            for (int x = 0; x < 64; x++)
            {
                int index = y * 64 + x;

                if (c8->display[index])
                {
                    pixels[index] = 0xFFFFFFFF;
                }
                else
                {
                    pixels[index] = 0xFF000000;
                }
            }
        }


        /* =========================
           Update texture
           ========================= */

        SDL_UpdateTexture(
            texture,
            NULL,
            pixels,
            64 * sizeof(uint32_t)
        );


        /* =========================
           Render
           ========================= */

        SDL_RenderClear(renderer);

        SDL_RenderCopy(
            renderer,
            texture,
            NULL,
            NULL
        );

        SDL_RenderPresent(renderer);


        /*
           CHIP-8 CPU speed.
           2 ms gives approximately
           500 instructions/second.
        */

        SDL_Delay(2);


        /* =========================
           Memory safety
           ========================= */

        if (c8->PC >= 4096)
        {
            printf("PC went outside memory.\n");
            running = 0;
        }
    }


    /* =========================
       CLEANUP
       ========================= */

    SDL_DestroyTexture(texture);

    SDL_DestroyRenderer(renderer);

    SDL_DestroyWindow(window);

    SDL_Quit();

    free(c8);

    printf("CHIP-8 emulator closed.\n");

    return 0;
}

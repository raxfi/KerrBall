#include "SDL3/SDL_events.h"
#include "SDL3/SDL_log.h"
#include "SDL3/SDL_pixels.h"
#include "SDL3/SDL_rect.h"
#include "SDL3/SDL_render.h"
#include "SDL3/SDL_timer.h"
#include "SDL3/SDL_video.h"
#include <SDL3/SDL.h>
#include <math.h>
#include <pthread.h>

#include "constants.h"

#define EXIT_FAILURE 1
#define EXIT_SUCCESS 0

#define MAX_TRAIL_POINTS 100000

#define MOUSE_WHEEL 1

typedef struct {
    double x;
    double y;
} Vec2;

typedef struct {
    Vec2 pos;
    Vec2 size;
    Vec2 velocity;
    Vec2 acceleration;
} Player;

typedef struct {
    SDL_Vertex* vertices;
    Uint32 num_vertices;
    int* indices;
    Uint32 num_indices;
} Shape;

typedef struct {
    Vec2 pos;
    double zoom;
} Camera;

typedef struct {
    Vec2 pos;
    double radius;
    double standard_gravity;
} Planet;

typedef struct {
    Vec2 points[MAX_TRAIL_POINTS];
    size_t head;
    size_t count;
} OrbitTrail;

typedef struct {
    Planet* planet;
    Player* player;
} SharedData;

Vec2 world_to_screen(Vec2 world_pos, Camera cam, Vec2 screen_size) {
    Vec2 screen_pos;
    screen_pos.x =
        (float)((world_pos.x - cam.pos.x) * cam.zoom + (screen_size.x / 2.0));
    screen_pos.y =
        (float)((world_pos.y - cam.pos.y) * cam.zoom + (screen_size.y / 2.0));

    return screen_pos;
}

Vec2 vec_add(Vec2 v1, Vec2 v2) { return (Vec2){v1.x + v2.x, v1.y + v2.y}; }
Vec2 vec_sub(Vec2 v1, Vec2 v2) { return (Vec2){v1.x - v2.x, v1.y - v2.y}; }
Vec2 vec_mul(Vec2 v1, double s) { return (Vec2){v1.x * s, v1.y * s}; }

double vec_magn_squared(Vec2 v) { return v.x * v.x + v.y * v.y; }

Vec2 vec_normalize(Vec2 v) {
    double magnitude = SDL_sqrt(vec_magn_squared(v));
    return (Vec2){v.x / magnitude, v.y / magnitude};
}

double newton_force(double distance, double mass_planet, double mass_sat) {
    return NEWTON_GRAVITY * mass_planet * mass_sat / (distance * distance);
}

Vec2 accel_vector(double standard_gravity, Vec2 distance) {
    double dist_magn_sq = vec_magn_squared(distance);
    if (dist_magn_sq < 1e-6)
        return (Vec2){0, 0};

    Vec2 dist_unit = vec_normalize(distance);

    double magn = standard_gravity / dist_magn_sq;

    return vec_mul(dist_unit, -magn);
}

Shape* circle(Vec2 pos, float radius, Uint32 steps, SDL_FColor color) {

    SDL_Vertex* verts = SDL_malloc(sizeof(SDL_Vertex) * steps);
    int* indices = SDL_malloc(sizeof(int) * (steps - 2) * 3);
    Shape* shape = SDL_malloc(sizeof(Shape));

    shape->vertices = verts;
    shape->indices = indices;

    shape->num_vertices = steps;
    shape->num_indices = (steps - 2) * 3;

    shape->vertices[0].position.x = pos.x;
    shape->vertices[0].position.y = pos.y;
    shape->vertices[0].color = color;

    for (Uint32 i = 1; i < steps; i++) {
        float ang = (2.0f * M_PI * (i - 1)) / (steps - 2);
        shape->vertices[i].position.x = radius * SDL_cosf(ang) + pos.x;
        shape->vertices[i].position.y = radius * SDL_sinf(ang) + pos.y;

        shape->vertices[i].color = color;
    }

    for (Uint32 i = 0; i < steps - 2; i++) {
        shape->indices[i * 3 + 0] = 0;
        shape->indices[i * 3 + 1] = i + 1;
        shape->indices[i * 3 + 2] = i + 2;
    }

    return shape;
}

void render_shape(SDL_Renderer* rend, Shape* shape) {
    SDL_RenderGeometry(rend, NULL, shape->vertices, shape->num_vertices,
                       shape->indices, shape->num_indices);
}

void free_shape(Shape* shape) {
    SDL_free(shape->vertices);
    SDL_free(shape->indices);
    SDL_free(shape);
}

void record_orbit(OrbitTrail* trail, Vec2 player_pos) {
    static Uint64 last_record_time = 0;
    Uint64 current_time = SDL_GetTicks();

    if (current_time - last_record_time > 10) {
        trail->points[trail->head] = player_pos;
        trail->head = (trail->head + 1) % MAX_TRAIL_POINTS;
        if (trail->count < MAX_TRAIL_POINTS)
            trail->count++;
        last_record_time = current_time;
    }
}

void* physics(void* arg) { return NULL; }

int main(int argc, char* argv[]) {
    if (!SDL_Init(SDL_INIT_VIDEO))
        return EXIT_FAILURE;

    Vec2 screen_size = {1000, 800};

    SDL_Window* pwindow;
    SDL_Renderer* prenderer;
    SDL_CreateWindowAndRenderer("Black Hole Simulator", screen_size.x,
                                screen_size.y, SDL_WINDOW_MAXIMIZED, &pwindow,
                                &prenderer);

    if (!pwindow || !prenderer) {
        SDL_LogError(SDL_LOG_PRIORITY_ERROR,
                     "Failed to create window with renderer");
        return EXIT_FAILURE;
    }

    SDL_SetRenderVSync(prenderer, SDL_RENDERER_VSYNC_ADAPTIVE);

    Camera cam = {{0, 0}, 1.5f};
    cam.zoom = 0.000001f;

    SDL_Event event;

    float prfx = 0.1f;
    Player player = {{-SOL * 100, -(double)50000000}, {2, 2}, {SOL, 0}};

    double delta_t = 0;

    double mass = 100000 * SOLAR_MASS;
    double schwarzschild = 2 * NEWTON_GRAVITY * mass / (SOL * SOL);
    Planet earth = {{0, 0}, schwarzschild, NEWTON_GRAVITY * mass};

    OrbitTrail trail = {.head = 0, .count = 0};

    bool running = true;
    int count;
    while (running) {
        Uint64 start = SDL_GetTicksNS();

        while (SDL_PollEvent(&event)) {
            switch (event.type) {
            case SDL_EVENT_QUIT:
                running = false;
#if MOUSE_WHEEL
            case SDL_EVENT_MOUSE_WHEEL: {
                if (event.wheel.y > 0) {
                    cam.zoom *= 1.1f;
                } else if (event.wheel.y < 0) {
                    cam.zoom *= 0.9f;
                }
            }
#endif
            }
        }

        const bool* keys = SDL_GetKeyboardState(NULL);

        // if (keys[SDL_SCANCODE_UP]) {
        //     cam.zoom += 3 * cam.zoom * delta_t;
        // }
        // if (keys[SDL_SCANCODE_DOWN]) {
        //     cam.zoom -= 3 * cam.zoom * delta_t;
        // }

        // Handle Player
        {
            player.acceleration = accel_vector(earth.standard_gravity,
                                               vec_sub(player.pos, earth.pos));

            player.velocity.x += (player.acceleration.x * delta_t);
            player.velocity.y += (player.acceleration.y * delta_t);

            if (sqrt(vec_magn_squared(player.velocity)) != SOL) {
                Vec2 vel_normalized = vec_normalize(player.velocity);
                player.velocity.x = vel_normalized.x * SOL;
                player.velocity.y = vel_normalized.y * SOL;
            }

            player.pos.x += player.velocity.x;
            player.pos.y += player.velocity.y;

            // cam.pos = player.pos;

            SDL_Log("Player Pos: %f %f", player.pos.x, player.pos.y);
            SDL_Log("Player Acceleration: %f %f", player.acceleration.x,
                    player.acceleration.y);
            SDL_Log("Player Velocity: %fc %fc (%fc)", player.velocity.x / SOL,
                    player.velocity.y / SOL,
                    sqrt(vec_magn_squared(player.velocity)) / SOL);
            SDL_Log("Zoom: %f", cam.zoom);
            SDL_Log("%d\n", count++);
        }

        // Render Frame
        {

            Vec2 player_pos = world_to_screen(player.pos, cam, screen_size);
            player_pos =
                vec_add(player_pos, (Vec2){-player.size.x / 2 * cam.zoom,
                                           -player.size.y / 2 * cam.zoom});
            SDL_FRect player_rect = {player_pos.x, player_pos.y,
                                     player.size.x * cam.zoom,
                                     player.size.y * cam.zoom};

            SDL_SetRenderDrawColor(prenderer, 0, 0, 0, 255);
            SDL_RenderClear(prenderer);

            Shape* shape =
                circle(world_to_screen(earth.pos, cam, screen_size),
                       earth.radius * cam.zoom, 500, (SDL_FColor){0, 1, 1, 1});
            render_shape(prenderer, shape);

            record_orbit(&trail, player.pos);

            SDL_SetRenderDrawColor(prenderer, 150, 150, 150, 255);
            for (int i = 0; i < trail.count - 1; i++) {
                int curr_idx =
                    (trail.head - trail.count + i + MAX_TRAIL_POINTS) %
                    MAX_TRAIL_POINTS;
                int next_idx = (curr_idx + 1) % MAX_TRAIL_POINTS;

                Vec2 p1 =
                    world_to_screen(trail.points[curr_idx], cam, screen_size);
                Vec2 p2 =
                    world_to_screen(trail.points[next_idx], cam, screen_size);

                SDL_RenderLine(prenderer, p1.x, p1.y, p2.x, p2.y);
            }

            SDL_SetRenderDrawColor(prenderer, 255, 0, 0, 255);
            SDL_RenderFillRect(prenderer, &player_rect);

            SDL_RenderPresent(prenderer);

            free_shape(shape);
        }

        Uint64 duration = SDL_GetTicksNS() - start;

        delta_t = (double)duration / 1000000000.0;
    }

    SDL_DestroyWindow(pwindow);
    SDL_DestroyRenderer(prenderer);
    SDL_Quit();

    return EXIT_SUCCESS;
}

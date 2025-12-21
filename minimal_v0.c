#include <pthread.h>
#include <stdbool.h>
#include "hub75gpu.h"   // for hub75_display_* types/functions
#include "pixels.h"     // for hub_line, hub_pixel, hub75_display_map_image_to_bcm

static uint16_t x_pos = 5;
static uint16_t prev_x_pos = 5;
static uint16_t x_direction = 1;

static void *render_loop(void *arg) {

    hub75_display_t *scene = (hub75_display_t *) arg;

    const RGB color = {255, 128, 64};
    const RGB black = {0, 0, 0};

    scene->stride = 2;

    while (scene->do_render) {

        /*
        // Clear previous line with black color
        hub_line(scene, prev_x_pos, 5, prev_x_pos, scene->height - 6, black);

        // Move x position
        prev_x_pos = x_pos;
        x_pos += x_direction;

        // Reverse direction at boundaries
        if (x_pos >= scene->width - 6 || x_pos <= 5) {
            x_direction *= -1;
        }

        // Draw vertical line at current x position©
        hub_line(scene, x_pos, 5, x_pos, scene->height - 6, color);
        */

        hub_line(scene, 10, 10, 60, 60, color);

        // map current image (NULL = use scene->image) to BCM bitplanes
        hub75_display_map_image_to_bcm(scene, NULL);

        // calculate_fps(scene->fps, scene->show_fps);
    }

    return NULL;
}

int main(int argc, char **argv) {

    // Parse command line into a new scene. Use -h to see available options.
    hub75_display_t *scene = hub75_display_parse_args(argc, argv);

    scene->stride = 3;

    // Validate configuration, allocate internal buffers, start internal threads, etc.
    hub75_display_start(scene);

    signal_handler_install();

    // create RGB -> BCM mapper thread
    if (pthread_create(&scene->mapper_thread, NULL, mapper_thread_main, scene) != 0) {
        scene->do_render = false;
    }

    pthread_create(&scene->render_thread, NULL, render_loop, scene);

    hub75_display_run(scene);

    // wait for threads to exit
    hub75_display_wait(scene);
    return 0;
}
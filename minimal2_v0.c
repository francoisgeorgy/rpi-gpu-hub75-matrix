#include <pthread.h>
// Changed the include syntax for the IDE to find the include dir.
//#include <rpihub75/hub75gpu.h>
// #include <rpihub75/pixels.h>
// #include <rpihub75/hub75gpu.h>
#include "hub75gpu.h"
#include "pixels.h"

static void* render_loop(void *arg) {
    // auto const scene = (hub75_display_t*)arg;

    hub75_display_t *scene = (hub75_display_t*)arg;
    // scene->stride = 3;

    while(scene->do_render) {
        const RGB color = {255, 128, 64};
        hub_pixel(scene, 32, 16, color);          // draw into scene->image
        hub_line(scene, 5, 5, 32, 32, color);
        hub_line_aa(scene, 5, 5, 32, 32, color);  // anti-aliased

        // Map scene->image (or pass an external RGB/RGBA buffer) into BCM bitplanes
        hub75_display_map_image_to_bcm(scene, nullptr);

        calculate_fps(scene->fps, scene->show_fps);
    }

    return nullptr;
}

int main(int argc, char **argv) {

    // Parse command line into a new scene. Use -h to see available options.
    hub75_display_t *scene = hub75_display_parse_args(argc, argv);

    scene->stride = 3;

    // Validate and allocate internal buffers
    hub75_display_start(scene);

    signal_handler_install();

    // Start your render thread
    pthread_create(&scene->render_thread, nullptr, render_loop, scene);

    // Drive the HUB75 output forever (until scene->do_render becomes false)
    hub75_display_run(scene);

    hub75_display_wait(scene);
    return 0;
}

#ifndef GLHEADLESS_H
#define GLHEADLESS_H

/**
 * @brief Initialize a headless OpenGL context and load function pointers.
 *
 * Creates a hidden window + OpenGL context suitable for offscreen rendering
 * (GPU format conversion via GLFormatConverter). Must be called before any
 * GL operations.
 *
 * @return 0 on success, non-zero on failure.
 */
int glInitHeadless();

/**
 * @brief Tear down the headless OpenGL context and release resources.
 */
void glShutdownHeadless();

#endif // GLHEADLESS_H

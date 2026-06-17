#ifndef GLHEADLESS_H
#define GLHEADLESS_H

/**
 * @brief Initialize a headless OpenGL context and load function pointers.
 *
 * Creates a hidden window + OpenGL context suitable for offscreen rendering
 * (GPU format conversion via GLFormatConverter). The context is released
 * after init so it can be acquired by any thread via glMakeHeadlessCurrent().
 *
 * @return 0 on success, non-zero on failure.
 */
int glInitHeadless();

/**
 * @brief Tear down the headless OpenGL context and release resources.
 */
void glShutdownHeadless();

/**
 * @brief Check whether a headless OpenGL context has been initialized.
 * @return true if glInitHeadless() was called successfully.
 */
bool glHasHeadlessContext();

/**
 * @brief Make the headless GL context current on the calling thread.
 * Must be called from the thread that will perform GL operations.
 * The context must not already be current on another thread.
 * @return true on success.
 */
bool glMakeHeadlessCurrent();

/**
 * @brief Release the headless GL context from the calling thread.
 */
void glMakeHeadlessNotCurrent();

#endif // GLHEADLESS_H

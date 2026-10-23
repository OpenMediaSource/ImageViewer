#ifndef GLHEADLESS_H
#define GLHEADLESS_H

/**
 * @brief Initialize a headless OpenGL context and load function pointers.
 *
 * Creates a hidden window + OpenGL context suitable for offscreen rendering
 * (GPU format conversion via GLFormatConverter). The context is released
 * after init so it can be acquired by any thread via GlMakeHeadlessCurrent().
 * A context that was current on the calling thread before init is restored.
 *
 * @return 0 on success, non-zero on failure.
 */
int GlInitHeadless();

/**
 * @brief Tear down the headless OpenGL context and release resources.
 *
 * Shutdown is skipped if the calling thread still owns the context or if
 * another thread is using it.
 */
void GlShutdownHeadless();

/**
 * @brief Check whether a headless OpenGL context has been initialized.
 * @return true if GlInitHeadless() was called successfully.
 */
bool GlHasHeadlessContext();

/**
 * @brief Make the headless GL context current on the calling thread.
 *
 * Calls are serialized process-wide and may be nested. The context previously
 * current on the calling thread is restored by the final release.
 *
 * @return true on success.
 */
bool GlMakeHeadlessCurrent();

/**
 * @brief Release the headless GL context from the calling thread.
 */
void GlMakeHeadlessNotCurrent();

/**
 * @brief Check whether the calling thread currently owns the headless context.
 */
bool GlIsHeadlessCurrent();

/**
 * @brief Whether the initialized headless context is OpenGL 3.3 or newer.
 */
bool GlHeadlessSupportsGL33();

/**
 * @brief RAII helper that initializes and acquires the headless context.
 */
class GlHeadlessScope
{
public:
    GlHeadlessScope();
    ~GlHeadlessScope();

    GlHeadlessScope(const GlHeadlessScope&) = delete;
    GlHeadlessScope& operator=(const GlHeadlessScope&) = delete;

    bool IsValid() const { return valid_; }

private:
    bool valid_;
};

/**
 * @brief Check whether Anime4K shader assets are available.
 */
bool GlAnime4KIsAvailable();

/**
 * @brief Last Anime4K error for the calling thread.
 */
const char* GlAnime4KLastError();

/**
 * @brief Run the Anime4K preset selected by IMAGEVIEW_ANIME4K_PRESET.
 *
 * The preset is selected inside the glheadless implementation (see
 * GlInitHeadless). This function is synchronous and uses the current headless
 * context when one is already current on the calling thread.
 *
 * @return 0 on success, non-zero on failure/disabled.
 */
int GlAnime4KScale(const unsigned char* srcRgba, int srcW, int srcH,
                   unsigned char* dstRgba, int dstW, int dstH);

#endif // GLHEADLESS_H

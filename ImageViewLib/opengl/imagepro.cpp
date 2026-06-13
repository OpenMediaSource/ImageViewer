#include "imagepro.h"
// Image processing using OpenGL shaders – full example
// Dependencies: GLFW, GLAD, stb_image, stb_image_write
// Compile with appropriate flags (see CMakeLists.txt or manual instructions)

#include "shaderloader.h"
#include "shaders_string.h"

// OpenGL loader
#include "glfuncs.h"

#include <iostream>
#include <vector>
#include <cassert>

static GLImageProDesc ImageProDesc[] = {
    {IMG_PRO_DEFAULT              ,"default",process_default_content},
    {IMG_PRO_DEFAULT_CODE         ,"default-code",process_default_code_content},
    {IMG_PRO_CRT                  ,"crt-screen",process_crt_screen_content},
    {IMG_PRO_GAUSSIAN_BLUR        ,"gaussian-blur",process_gaussian_blur_content},
    {IMG_PRO_BLOOM                ,"bloom",process_bloom_content},
    {IMG_PRO_GRAYSCALE            ,"grayscale",process_grayscale_content},
    {IMG_PRO_BOX_BLUR             ,"box-blur",process_box_blur_content},
    {IMG_PRO_CONVOLUTION          ,"convolution",process_convolution_content},
    {IMG_PRO_NOISE_REMOVER        ,"noise-remover",process_noise_remover_content},
    {IMG_PRO_RGBA                 ,"rgba",process_rgba_content},
    {IMG_PRO_CARTOON              ,"cartoon",process_cartoon_content},
    {IMG_PRO_EMBOSS_WHITE         ,"emboss-white",process_emboss_white_content},
    {IMG_PRO_BUMP                 ,"bump",process_bump_content},
    {IMG_PRO_MOTION_BLUR          ,"motion-blur",process_motion_blur_content},
    {IMG_PRO_RADIAL_BLUR          ,"radial-blur",process_radial_blur_content},
    {IMG_PRO_VIGNETTE             ,"vignette",process_vignette_content},
    {IMG_PRO_SEPIA                ,"sepia",process_sepia_content},
    {IMG_PRO_INVERSION            ,"inversion",process_inversion_content},
    {IMG_PRO_FISH_EYE             ,"fish-eye",process_fish_eye_content},
    {IMG_PRO_BARREL               ,"barrel",process_barrel_content},
    {IMG_PRO_ANTI_FISH_EYE        ,"anti-fish-eye",process_anti_fish_eye_content},
    {IMG_PRO_OUTLINES_WHITE       ,"outlines_white",process_outlines_white_content},
    {IMG_PRO_COMIC                ,"comic",process_comic_content},
    {IMG_PRO_SIMPLE_CARTOON       ,"simple_cartoon",process_simple_cartoon_content},
    {IMG_PRO_MONOCHROME_PALETTE   ,"monochrome-palette",process_monochrome_palette_content},
    {IMG_PRO_CGA_PALETTE          ,"cga-palette",process_cga_palette_content},
    {IMG_PRO_EGA_PALETTE          ,"ega-palette",process_ega_palette_content},
    {IMG_PRO_VGA_PALETTE          ,"vga-palette",process_vga_palette_content}
};


GLImageProcess::GLImageProcess(unsigned char* d, int w, int h, int c, int type) :
    width(w), height(h), channles(c), data(d), proType(type)
{
}
GLImageProcess::~GLImageProcess()
{
    glDeleteTextures(1, &inputTexture);
    glDeleteTextures(1, &renderTexture);
    glDeleteRenderbuffers(1, &rbo);
    glDeleteFramebuffers(1, &fbo);
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteBuffers(1, &EBO);
}

void GLImageProcess::createOffScreenBuffer()
{

    // ---------- Create framebuffer object (FBO) for offscreen rendering ----------
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);

    // Create a texture to render into (same size as input image)
    glGenTextures(1, &renderTexture);
    glBindTexture(GL_TEXTURE_2D, renderTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, renderTexture, 0);

    // Attach a renderbuffer for depth/stencil (not strictly needed for 2D image processing, but good practice)
    glGenRenderbuffers(1, &rbo);
    glBindRenderbuffer(GL_RENDERBUFFER, rbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rbo);

    // Check framebuffer completeness
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "Framebuffer not complete!" << std::endl;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
// -----------------------------------------------------------------------------
//  Helper: create full-screen quad VAO, VBO, and EBO (two triangles)
// -----------------------------------------------------------------------------
void GLImageProcess::createQuad() {
    // Vertex attributes: position (x,y) and texture coordinates (u,v)
    float vertices[] = {
        // positions       // texCoords
        -1.0f,  1.0f,     0.0f, 1.0f,  // top-left
        -1.0f, -1.0f,     0.0f, 0.0f,  // bottom-left
         1.0f, -1.0f,     1.0f, 0.0f,  // bottom-right
         1.0f,  1.0f,     1.0f, 1.0f   // top-right
    };
    unsigned int indices[] = {
        0, 1, 2,  // first triangle
        0, 2, 3   // second triangle
    };

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    // position attribute (location = 0)
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // texture coordinate attribute (location = 1)
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

// -----------------------------------------------------------------------------
//  Helper: load image from file into an OpenGL texture
// -----------------------------------------------------------------------------
unsigned int GLImageProcess::loadTexture(unsigned char* data, int channels)
{
    unsigned int textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    int format = channels == 3 ? GL_RGB : GL_RGBA;
    glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
    //glGenerateMipmap(GL_TEXTURE_2D);

    // set texture filtering parameters
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return textureID;
}

// -----------------------------------------------------------------------------
//  Helper: read pixels from currently bound framebuffer and save as PNG
// -----------------------------------------------------------------------------
bool GLImageProcess::readPixel(unsigned char* pixels) {
    assert(pixels != NULL);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    return true;
}
void GLImageProcess::render()
{
    createOffScreenBuffer();
    inputTexture = loadTexture(data, channles);
    // ---------- Load and compile shaders ----------
    ShaderLoader shader(process_default_content, ImageProDesc[proType].fragString);
    createQuad();
    // ---------- Render ----------
    // Bind the FBO as the rendering target
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width, height);

    // Clear the framebuffer
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // Use our shader program
    shader.use();
    shader.setInt("display", 0); // bind texture unit 0

    // Activate texture unit 0 and bind the input image
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, inputTexture);

    // Draw the full-screen quad
    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);

    // Ensure all drawing commands have finished
    glFinish();
}
#if 0
// -----------------------------------------------------------------------------
//  Main
// -----------------------------------------------------------------------------
int main(int argc, char* argv[]) {
    // ---------- Initialize GLFW and create OpenGL context ----------
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return -1;
    }
    // Request OpenGL 3.3 core profile
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // Create a hidden window (we only do offscreen rendering)
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    GLFWwindow* window = glfwCreateWindow(800, 600, "Image Processor", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    // ---------- Load OpenGL function pointers with GLAD ----------
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }
    //data, width,height,channles read from image
    unsigned int type = IMG_PRO_GAUSSIAN_BLUR;
    GLImageProcess imgPro(data,width,height,channels,type);

    imgPro.render();
    //output need has same size with data
    imgPro.readPixel(output);
    glfwDestroyWindow(window);
    glfwTerminate();

    std::cout << "Processing finished successfully." << std::endl;
    return 0;
}
#endif
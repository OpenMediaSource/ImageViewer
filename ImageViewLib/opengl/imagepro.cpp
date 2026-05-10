#include "imagepro.h"
// Image processing using OpenGL shaders – full example
// Dependencies: GLFW, GLAD, stb_image, stb_image_write
// Compile with appropriate flags (see CMakeLists.txt or manual instructions)

#include "shaderloader.h"
#include "shaders_string.h"

// OpenGL loader and window management
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <iostream>
#include <vector>

static GLImageProDesc ImageProDesc = {
    {IMG_PRO_DEFAULT              ,"default-code",default_code_content},
    {IMG_PRO_CRT                  ,"crt-screen",crt_screen_content},
    {IMG_PRO_GAUSSIAN_BLUR        ,"gaussian-blur",gaussian_blur_content},
    {IMG_PRO_BLOOM                ,"bloom",bloom_content},
    {IMG_PRO_GRAYSCALE            ,"grayscale",grayscale_content},
    {IMG_PRO_BOX_BLUR             ,"box-blur",box_blur_content},
    {IMG_PRO_CONVOLUTION          ,"convolution",convolution_content},
    {IMG_PRO_NOISE_REMOVER        ,"noise-remover",noise_remover_content},
    {IMG_PRO_RGBA                 ,"rgba",rgba_content},
    {IMG_PRO_CARTOON              ,"cartoon",cartoon_content},
    {IMG_PRO_EMBOSS_WHITE         ,"emboss-white",emboss_white_content},
    {IMG_PRO_BUMP                 ,"bump",bump_content},
    {IMG_PRO_MOTION_BLUR          ,"motion-blur",motion_blur_content},
    {IMG_PRO_RADIAL_BLUR          ,"radial-blur",radial_blur_content},
    {IMG_PRO_VIGNETTE             ,"vignette",vignette_content},
    {IMG_PRO_SEPIA                ,"sepia",sepia_content,
    {IMG_PRO_INVERSION            ,"inversion",inversion_content},
    {IMG_PRO_FISH_EYE             ,"fish-eye",fish_eye_content},
    {IMG_PRO_BARREL               ,"barrel",barrel_content},
    {IMG_PRO_ANTI_FISH_EYE        ,"anti-fish-eye",anti_fish_eye_content},
    {IMG_PRO_OUTLINES_WHITE       ,"outlines_white",outlines_white_content},
    {IMG_PRO_COMIC                ,"comic",comic_content},
    {IMG_PRO_SIMPLE_CARTOON       ,"simple_cartoon",simple_cartoon_content},
    {IMG_PRO_MONOCHROME_PALETTE   ,"monochrome-palette",monochrome_palette_content},
    {IMG_PRO_CGA_PALETTE          ,"cga-palette",cga_palette_content},
    {IMG_PRO_EGA_PALETTE          ,"ega-palette",ega_palette_content},
    {IMG_PRO_VGA_PALETTE          ,"vga-palette",vga_palette_content}
};


GLImageProcess::GLImageProcess(unsigned char* d,int w,int h,int c,int type):
    width(w),height(h),channles(c),data(d),proType(type)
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
    unsigned int renderTexture;
    glGenTextures(1, &renderTexture);
    glBindTexture(GL_TEXTURE_2D, renderTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, imgWidth, imgHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, renderTexture, 0);
    
    // Attach a renderbuffer for depth/stencil (not strictly needed for 2D image processing, but good practice)
    glGenRenderbuffers(1, &rbo);
    glBindRenderbuffer(GL_RENDERBUFFER, rbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, imgWidth, imgHeight);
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
unsigned int loadTexture(unsigned char* data, int channels)
{
    unsigned int textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    int format = channels == 3 ? GL_RGB : GL_RGBA;
    glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);

    // set texture filtering parameters
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (data)
        free(data);
    return textureID;
}

// -----------------------------------------------------------------------------
//  Helper: read pixels from currently bound framebuffer and save as PNG
// -----------------------------------------------------------------------------
bool readPixel(unsigned char* pixels) {
    assert(pixels != NULL);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
}
void render()
{
    inputTexture = loadTexture(data,channels);
    // ---------- Load and compile shaders ----------
    Shader shader(vertPath, fragPath);
    createQuad(quadVAO, quadVBO, quadEBO);
    
    // ---------- Render ----------
    // Bind the FBO as the rendering target
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, imgWidth, imgHeight);
    
    // Clear the framebuffer
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    
    // Use our shader program
    shader.use();
    shader.setInt("uTexture", 0); // bind texture unit 0
    
    // Activate texture unit 0 and bind the input image
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, inputTexture);
    
    // Draw the full-screen quad
    glBindVertexArray(quadVAO);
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
    // ---------- Parse command line arguments ----------
    // Usage: ./processor input_image.png output_image.png vertex_shader.glsl fragment_shader.glsl
    std::string inputPath  = (argc > 1) ? argv[1] : "input.png";
    std::string outputPath = (argc > 2) ? argv[2] : "output.png";
    std::string vertPath   = (argc > 3) ? argv[3] : "vertex_shader.glsl";
    std::string fragPath   = (argc > 4) ? argv[4] : "fragment_shader.glsl";
    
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
    
    // ---------- Load input image ----------
    int imgWidth, imgHeight;
    unsigned int inputTexture = loadTexture(inputPath, imgWidth, imgHeight);
    if (inputTexture == 0) {
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }
    
    // ---------- Create framebuffer object (FBO) for offscreen rendering ----------
    unsigned int fbo;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    
    // Create a texture to render into (same size as input image)
    unsigned int renderTexture;
    glGenTextures(1, &renderTexture);
    glBindTexture(GL_TEXTURE_2D, renderTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, imgWidth, imgHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, renderTexture, 0);
    
    // Attach a renderbuffer for depth/stencil (not strictly needed for 2D image processing, but good practice)
    unsigned int rbo;
    glGenRenderbuffers(1, &rbo);
    glBindRenderbuffer(GL_RENDERBUFFER, rbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, imgWidth, imgHeight);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rbo);
    
    // Check framebuffer completeness
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "Framebuffer not complete!" << std::endl;
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    
    // ---------- Load and compile shaders ----------
    Shader shader(vertPath, fragPath);
    
    // ---------- Create full-screen quad VAO ----------
    unsigned int quadVAO, quadVBO, quadEBO;
    createQuad(quadVAO, quadVBO, quadEBO);
    
    // ---------- Render ----------
    // Bind the FBO as the rendering target
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, imgWidth, imgHeight);
    
    // Clear the framebuffer
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    
    // Use our shader program
    shader.use();
    shader.setInt("uTexture", 0); // bind texture unit 0
    
    // Activate texture unit 0 and bind the input image
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, inputTexture);
    
    // Draw the full-screen quad
    glBindVertexArray(quadVAO);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
    
    // Ensure all drawing commands have finished
    glFinish();
    
    // ---------- Read the rendered pixels and save the image ----------
    dumpImage(outputPath, imgWidth, imgHeight);
    
    // ---------- Cleanup ----------
    glDeleteTextures(1, &inputTexture);
    glDeleteTextures(1, &renderTexture);
    glDeleteRenderbuffers(1, &rbo);
    glDeleteFramebuffers(1, &fbo);
    glDeleteVertexArrays(1, &quadVAO);
    glDeleteBuffers(1, &quadVBO);
    glDeleteBuffers(1, &quadEBO);
    
    glfwDestroyWindow(window);
    glfwTerminate();
    
    std::cout << "Processing finished successfully." << std::endl;
    return 0;
}
#endif
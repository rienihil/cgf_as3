#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <fstream>
#include <sstream>
#include <vector>
#include <iostream>

struct Triangle { glm::vec3 a, b, c, color; };
std::vector<glm::vec3> vertices;
std::vector<unsigned int> indices;
std::vector<Triangle> faces;

float camAngle = 0.0f;
float camRadius = 2.0f;
float camHeight = 0.3f;
bool  usePerspective = true;

const char* vertexShaderSource = R"(
#version 330 core
layout(location=0) in vec3 vPos;
layout(location=1) in vec3 vColor;
uniform mat4 MVP;
out vec3 Color;
void main() {
    Color = vColor;
    gl_Position = MVP * vec4(vPos,1.0);
}
)";

const char* fragmentShaderSource = R"(
#version 330 core
in vec3 Color;
out vec4 FragColor;
void main() {
    FragColor = vec4(Color,1.0);
}
)";

void loadSMF(const std::string& filename) {
    std::ifstream in(filename);
    if (!in) {
        std::cerr << "Cannot open " << filename << "\n";
        exit(1);
    }

    std::string type;
    float x, y, z;
    unsigned int a, b, c;
    while (in >> type) {
        if (type == "v") {
            in >> x >> y >> z;
            vertices.emplace_back(x, y, z);
        }
        else if (type == "f") {
            in >> a >> b >> c;
            indices.insert(indices.end(), { a - 1,b - 1,c - 1 });
        }
    }
}

void computeNormals() {
    for (size_t i = 0; i < indices.size(); i += 3) {
        glm::vec3 A = vertices[indices[i]];
        glm::vec3 B = vertices[indices[i + 1]];
        glm::vec3 C = vertices[indices[i + 2]];

        glm::vec3 N = glm::normalize(glm::cross(B - A, C - A));
        glm::vec3 color = glm::abs(N);
        faces.push_back({ A,B,C,color });
    }
}

GLuint VAO, VBO;
void setupBuffers() {
    std::vector<float> data;
    for (auto& t : faces) {
        glm::vec3 v[3] = { t.a,t.b,t.c };
        for (int i = 0; i < 3; i++) {
            data.insert(data.end(), { v[i].x,v[i].y,v[i].z,
                                     t.color.r,t.color.g,t.color.b });
        }
    }

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float),
        data.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
        (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
}

glm::mat4 getProjection(float aspect) {
    if (usePerspective)
        return glm::perspective(glm::radians(60.0f), aspect, 0.1f, 100.0f);
    else
        return glm::ortho(-1.5f, 1.5f, -1.5f, 1.5f, 0.1f, 100.0f);
}

glm::vec3 getCameraPos() {
    return glm::vec3(camRadius * cos(camAngle),
        camRadius * sin(camAngle),
        camHeight);
}

void processInput(GLFWwindow* w) {
    if (glfwGetKey(w, GLFW_KEY_LEFT) == GLFW_PRESS)
        camAngle -= 0.02f;
    if (glfwGetKey(w, GLFW_KEY_RIGHT) == GLFW_PRESS)
        camAngle += 0.02f;
    if (glfwGetKey(w, GLFW_KEY_UP) == GLFW_PRESS)
        camHeight += 0.02f;
    if (glfwGetKey(w, GLFW_KEY_DOWN) == GLFW_PRESS)
        camHeight -= 0.02f;
    if (glfwGetKey(w, GLFW_KEY_W) == GLFW_PRESS)
        camRadius -= 0.02f;
    if (glfwGetKey(w, GLFW_KEY_S) == GLFW_PRESS)
        camRadius += 0.02f;

    static bool pHeld = false;
    if (glfwGetKey(w, GLFW_KEY_P) == GLFW_PRESS && !pHeld) {
        usePerspective = !usePerspective;
        std::cout << (usePerspective ? "Perspective\n" : "Orthographic\n");
        pHeld = true;
    }
    if (glfwGetKey(w, GLFW_KEY_P) == GLFW_RELEASE)
        pHeld = false;

    if (glfwGetKey(w, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(w, true);
}

GLuint makeShaderProgram() {
    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vertexShaderSource, nullptr);
    glCompileShader(vs);

    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fragmentShaderSource, nullptr);
    glCompileShader(fs);

    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);

    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

int main(int argc, char** argv) {
    if (!glfwInit()) {
        std::cerr << "GLFW init failed\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(800, 800, "Flat Shading", nullptr, nullptr);
    if (!window) { std::cerr << "Failed to create window\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD\n";
        return -1;
    }

    if (argc < 2) {
        std::cerr << "Usage: ./flatshading model.smf\n";
        return 0;
    }

    loadSMF(argv[1]);
    computeNormals();
    setupBuffers();
    GLuint prog = makeShaderProgram();
    glEnable(GL_DEPTH_TEST);
    GLint mvpLoc = glGetUniformLocation(prog, "MVP");

    std::cout << "Controls:\n";
    std::cout << "Arrow keys - move camera up/down/rotate\n";
    std::cout << "W/S - zoom in/out\n";
    std::cout << "P - toggle projection\n";
    std::cout << "ESC - exit\n";

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        processInput(window);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 M = glm::rotate(glm::mat4(1.0f),
            glm::radians(90.0f),
            glm::vec3(1, 0, 0));

        glm::vec3 eye = getCameraPos();
        glm::mat4 V = glm::lookAt(eye, glm::vec3(0, 0, 0), glm::vec3(0, 0, 1));

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        glm::mat4 P = getProjection((float)width / height);
        glm::mat4 MVP = P * V * M;

        glUseProgram(prog);
        glUniformMatrix4fv(mvpLoc, 1, GL_FALSE, glm::value_ptr(MVP));
        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)faces.size() * 3);

        glfwSwapBuffers(window);
    }

    glfwTerminate();
    return 0;
}

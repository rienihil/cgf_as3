#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <fstream>
#include <iostream>

struct Vertex { glm::vec3 pos, normal; };
struct Material {
    glm::vec3 ambient, diffuse, specular;
    float shininess;
};
struct Light {
    glm::vec3 ambient, diffuse, specular;
};

std::vector<glm::vec3> vertices;
std::vector<unsigned int> indices;
std::vector<Vertex> verts;

GLuint VAO, VBO, EBO;
bool rotateLight = false;
bool useGouraud = false;
float camAngle = 0.0f, camRadius = 2.0f, camHeight = 0.3f;

std::vector<Material> materials;
int currentMaterial = 0;

Light light1 = { glm::vec3(0.2f), glm::vec3(0.6f), glm::vec3(1.0f) };
Light light2 = { glm::vec3(0.1f), glm::vec3(0.5f), glm::vec3(1.0f) };

const char* gouraudVS = R"(
#version 330 core
layout(location=0) in vec3 vPos;
layout(location=1) in vec3 vNormal;

uniform mat4 model, view, projection;
uniform vec3 lightPos1, lightPos2, viewPos;

struct Material { vec3 ambient; vec3 diffuse; vec3 specular; float shininess; };
struct Light { vec3 ambient; vec3 diffuse; vec3 specular; };
uniform Material material;
uniform Light light1;
uniform Light light2;

out vec3 Color;

vec3 applyLight(Light light, vec3 lightPos, vec3 FragPos, vec3 N, vec3 V) {
    vec3 L = normalize(lightPos - FragPos);
    vec3 R = reflect(-L, N);
    vec3 ambient = light.ambient * material.ambient;
    float diff = max(dot(N,L),0.0);
    vec3 diffuse = light.diffuse * (diff * material.diffuse);
    float spec = pow(max(dot(V,R),0.0), material.shininess);
    vec3 specular = light.specular * (spec * material.specular);
    return ambient + diffuse + specular;
}

void main(){
    vec3 FragPos = vec3(model * vec4(vPos,1.0));
    vec3 N = normalize(mat3(transpose(inverse(model))) * vNormal);
    vec3 V = normalize(viewPos - FragPos);
    Color = applyLight(light1, lightPos1, FragPos, N, V)
          + applyLight(light2, lightPos2, FragPos, N, V);
    gl_Position = projection * view * vec4(FragPos,1.0);
}
)";

const char* gouraudFS = R"(
#version 330 core
in vec3 Color;
out vec4 FragColor;
void main(){ FragColor = vec4(Color,1.0); }
)";

const char* phongVS = R"(
#version 330 core
layout(location=0) in vec3 vPos;
layout(location=1) in vec3 vNormal;
uniform mat4 model, view, projection;
out vec3 FragPos, Normal;
void main(){
    FragPos = vec3(model * vec4(vPos,1.0));
    Normal = mat3(transpose(inverse(model))) * vNormal;
    gl_Position = projection * view * vec4(FragPos,1.0);
}
)";

const char* phongFS = R"(
#version 330 core
in vec3 FragPos, Normal;
out vec4 FragColor;

uniform vec3 lightPos1, lightPos2, viewPos;
struct Material { vec3 ambient; vec3 diffuse; vec3 specular; float shininess; };
struct Light { vec3 ambient; vec3 diffuse; vec3 specular; };
uniform Material material;
uniform Light light1;
uniform Light light2;

vec3 applyLight(Light light, vec3 lightPos, vec3 FragPos, vec3 N, vec3 V) {
    vec3 L = normalize(lightPos - FragPos);
    vec3 R = reflect(-L, N);
    vec3 ambient = light.ambient * material.ambient;
    float diff = max(dot(N,L),0.0);
    vec3 diffuse = light.diffuse * (diff * material.diffuse);
    float spec = pow(max(dot(V,R),0.0), material.shininess);
    vec3 specular = light.specular * (spec * material.specular);
    return ambient + diffuse + specular;
}

void main(){
    vec3 n = normalize(Normal);
    vec3 V = normalize(viewPos - FragPos);
    vec3 result = applyLight(light1, lightPos1, FragPos, n, V)
                + applyLight(light2, lightPos2, FragPos, n, V);
    FragColor = vec4(result,1.0);
}
)";

void loadSMF(const std::string& f) {
    std::ifstream in(f);
    if (!in) { std::cerr << "Cannot open " << f << "\n"; exit(1); }
    std::string t; float x, y, z; unsigned int a, b, c;
    while (in >> t) {
        if (t == "v") { in >> x >> y >> z; vertices.emplace_back(x, y, z); }
        else if (t == "f") { in >> a >> b >> c; indices.insert(indices.end(), { a - 1,b - 1,c - 1 }); }
    }
}

void computeNormals() {
    std::vector<glm::vec3> n(vertices.size(), glm::vec3(0));
    for (size_t i = 0; i < indices.size(); i += 3) {
        unsigned int ia = indices[i], ib = indices[i + 1], ic = indices[i + 2];
        glm::vec3 A = vertices[ia], B = vertices[ib], C = vertices[ic];
        glm::vec3 N = glm::normalize(glm::cross(B - A, C - A));
        n[ia] += N; n[ib] += N; n[ic] += N;
    }
    for (size_t i = 0; i < vertices.size(); ++i)
        verts.push_back({ vertices[i], glm::normalize(n[i]) });
}

GLuint makeProgram(const char* vs, const char* fs) {
    GLuint v = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(v, 1, &vs, nullptr); glCompileShader(v);
    GLuint f = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(f, 1, &fs, nullptr); glCompileShader(f);
    GLuint p = glCreateProgram();
    glAttachShader(p, v); glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

void setupBuffers() {
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(Vertex), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

glm::vec3 getCamPos() {
    return glm::vec3(camRadius * cos(camAngle), camRadius * sin(camAngle), camHeight);
}

void input(GLFWwindow* w) {
    if (glfwGetKey(w, GLFW_KEY_LEFT) == GLFW_PRESS) camAngle -= 0.02f;
    if (glfwGetKey(w, GLFW_KEY_RIGHT) == GLFW_PRESS) camAngle += 0.02f;
    if (glfwGetKey(w, GLFW_KEY_W) == GLFW_PRESS) camRadius -= 0.02f;
    if (glfwGetKey(w, GLFW_KEY_S) == GLFW_PRESS) camRadius += 0.02f;
    if (glfwGetKey(w, GLFW_KEY_UP) == GLFW_PRESS) camHeight += 0.02f;
    if (glfwGetKey(w, GLFW_KEY_DOWN) == GLFW_PRESS) camHeight -= 0.02f;

    static bool g = false, l = false, m = false;
    if (glfwGetKey(w, GLFW_KEY_G) == GLFW_PRESS && !g) { useGouraud = !useGouraud; std::cout << (useGouraud ? "Gouraud\n" : "Phong\n"); g = true; }
    if (glfwGetKey(w, GLFW_KEY_G) == GLFW_RELEASE)g = false;
    if (glfwGetKey(w, GLFW_KEY_L) == GLFW_PRESS && !l) { rotateLight = !rotateLight; std::cout << (rotateLight ? "Light rotating\n" : "Light stopped\n"); l = true; }
    if (glfwGetKey(w, GLFW_KEY_L) == GLFW_RELEASE)l = false;
    if (glfwGetKey(w, GLFW_KEY_M) == GLFW_PRESS && !m) { currentMaterial = (currentMaterial + 1) % materials.size(); std::cout << "Material " << currentMaterial + 1 << "\n"; m = true; }
    if (glfwGetKey(w, GLFW_KEY_M) == GLFW_RELEASE)m = false;
    if (glfwGetKey(w, GLFW_KEY_ESCAPE) == GLFW_PRESS)glfwSetWindowShouldClose(w, true);
}

int main(int argc, char** argv) {
    if (!glfwInit()) { std::cerr << "GLFW fail\n"; return -1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* w = glfwCreateWindow(800, 800, "Lighting & Shading (Two Lights)", NULL, NULL);
    if (!w) { glfwTerminate(); return-1; }
    glfwMakeContextCurrent(w);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { return -1; }

    if (argc < 2) { std::cerr << "Usage: ./scene model.smf\n"; return 0; }
    loadSMF(argv[1]); computeNormals(); setupBuffers();

    GLuint progG = makeProgram(gouraudVS, gouraudFS);
    GLuint progP = makeProgram(phongVS, phongFS);
    glEnable(GL_DEPTH_TEST);

    materials = {
        { {0.6f,0.2f,0.2f},{0.9f,0.1f,0.1f},{0.8f,0.8f,0.8f},80.0f },
        { {0.1f,0.4f,0.1f},{0.2f,0.7f,0.2f},{0.1f,0.1f,0.1f},8.0f },
        { {0.1f,0.1f,0.4f},{0.3f,0.3f,0.8f},{0.3f,0.1f,1.0f},50.0f }
    };

    std::cout << "Keys: Arrows move, W/S zoom, G=Gouraud/Phong, L=rotate light, M=material\n";

    while (!glfwWindowShouldClose(w)) {
        glfwPollEvents(); input(w);
        glClearColor(0.1f, 0.1f, 0.12f, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 model = glm::rotate(glm::mat4(1), glm::radians(90.0f), glm::vec3(1, 0, 0));
        glm::vec3 eye = getCamPos();
        glm::mat4 view = glm::lookAt(eye, glm::vec3(0, 0, 0), glm::vec3(0, 0, 1));
        int W, H; glfwGetFramebufferSize(w, &W, &H);
        glm::mat4 proj = glm::perspective(glm::radians(60.0f), (float)W / H, 0.1f, 100.0f);

        static float angle = 0;
        if (rotateLight) angle += 0.01f;
        glm::vec3 lightPos1(1.5f * cos(angle), 1.5f * sin(angle), 1.0f);
        glm::vec3 lightPos2 = eye + glm::vec3(0.0f, 0.0f, 0.2f);

        GLuint prog = useGouraud ? progG : progP;
        glUseProgram(prog);

        glUniformMatrix4fv(glGetUniformLocation(prog, "model"), 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(glGetUniformLocation(prog, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(prog, "projection"), 1, GL_FALSE, glm::value_ptr(proj));
        glUniform3fv(glGetUniformLocation(prog, "lightPos1"), 1, glm::value_ptr(lightPos1));
        glUniform3fv(glGetUniformLocation(prog, "lightPos2"), 1, glm::value_ptr(lightPos2));
        glUniform3fv(glGetUniformLocation(prog, "viewPos"), 1, glm::value_ptr(eye));

        Material m = materials[currentMaterial];
        glUniform3fv(glGetUniformLocation(prog, "material.ambient"), 1, glm::value_ptr(m.ambient));
        glUniform3fv(glGetUniformLocation(prog, "material.diffuse"), 1, glm::value_ptr(m.diffuse));
        glUniform3fv(glGetUniformLocation(prog, "material.specular"), 1, glm::value_ptr(m.specular));
        glUniform1f(glGetUniformLocation(prog, "material.shininess"), m.shininess);

        glUniform3fv(glGetUniformLocation(prog, "light1.ambient"), 1, glm::value_ptr(light1.ambient));
        glUniform3fv(glGetUniformLocation(prog, "light1.diffuse"), 1, glm::value_ptr(light1.diffuse));
        glUniform3fv(glGetUniformLocation(prog, "light1.specular"), 1, glm::value_ptr(light1.specular));

        glUniform3fv(glGetUniformLocation(prog, "light2.ambient"), 1, glm::value_ptr(light2.ambient));
        glUniform3fv(glGetUniformLocation(prog, "light2.diffuse"), 1, glm::value_ptr(light2.diffuse));
        glUniform3fv(glGetUniformLocation(prog, "light2.specular"), 1, glm::value_ptr(light2.specular));

        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, (GLsizei)indices.size(), GL_UNSIGNED_INT, 0);
        glfwSwapBuffers(w);
    }
    glfwTerminate(); return 0;
}

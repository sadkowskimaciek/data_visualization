#include <GL/glew.h>
#include <SFML/Window.hpp>
#include <SFML/Graphics.hpp>
#include <SFML/OpenGL.hpp>
#include <SFML/System/Time.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <string>
#include <sstream>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

// Vertex Shader z obsługą oświetlenia
const char* vertexShaderSource = R"(
    #version 330 core
    layout (location = 0) in vec3 aPos;
    layout (location = 1) in vec3 aNormal;
    layout (location = 2) in vec2 aTexCoord;

    out vec3 FragPos;
    out vec3 Normal;
    out vec2 TexCoord;

    uniform mat4 model;
    uniform mat4 view;
    uniform mat4 proj;

    void main()
    {
        FragPos = vec3(model * vec4(aPos, 1.0));
        Normal = mat3(transpose(inverse(model))) * aNormal;
        TexCoord = aTexCoord;
        gl_Position = proj * view * vec4(FragPos, 1.0);
    }
)";

// Fragment Shader z oświetleniem Phonga (ambient + diffuse + specular)
const char* fragmentShaderSource = R"(
    #version 330 core
    in vec3 FragPos;
    in vec3 Normal;
    in vec2 TexCoord;

    out vec4 FragColor;

    uniform sampler2D texture1;
    uniform vec3 lightPos;
    uniform vec3 viewPos;
    uniform vec3 lightColor;

    uniform bool ambientEnabled;
    uniform bool diffuseEnabled;
    uniform bool specularEnabled;

    uniform float ambientStrength;
    uniform float diffuseStrength;
    uniform float specularStrength;
    uniform int shininess;

    void main()
    {
        vec3 objectColor = texture(texture1, TexCoord).rgb;
        vec3 result = vec3(0.0);

        // Ambient (światło otoczenia)
        if (ambientEnabled) {
            vec3 ambient = ambientStrength * lightColor;
            result += ambient * objectColor;
        }

        // Diffuse (światło rozproszone)
        if (diffuseEnabled) {
            vec3 norm = normalize(Normal);
            vec3 lightDir = normalize(lightPos - FragPos);
            float diff = max(dot(norm, lightDir), 0.0);
            vec3 diffuse = diffuseStrength * diff * lightColor;
            result += diffuse * objectColor;
        }

        // Specular (światło odbite/połysk)
        if (specularEnabled) {
            vec3 norm = normalize(Normal);
            vec3 lightDir = normalize(lightPos - FragPos);
            vec3 viewDir = normalize(viewPos - FragPos);
            vec3 reflectDir = reflect(-lightDir, norm);
            float spec = pow(max(dot(viewDir, reflectDir), 0.0), shininess);
            vec3 specular = specularStrength * spec * lightColor;
            result += specular;
        }

        FragColor = vec4(result, 1.0);
    }
)";

// Globalne zmienne kamery
glm::vec3 cameraPos = glm::vec3(0.0f, 0.0f, 3.0f);
glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);

double yaw = -90.0;
double pitch = 0.0;
double sensitivity = 0.1;

// Zmienne oświetlenia
glm::vec3 lightPos(1.2f, 1.0f, 2.0f);
glm::vec3 lightColor(1.0f, 1.0f, 1.0f);

bool ambientEnabled = true;
bool diffuseEnabled = true;
bool specularEnabled = true;

float ambientStrength = 0.3f;
float diffuseStrength = 1.0f;
float specularStrength = 0.5f;
int shininess = 32;

GLuint compileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);

    GLint success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetShaderInfoLog(shader, 512, NULL, infoLog);
        std::cerr << "BLAD::SHADER::KOMPILACJA\n" << infoLog << std::endl;
    }
    return shader;
}

GLuint createShaderProgram(const char* vsSource, const char* fsSource) {
    GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vsSource);
    GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fsSource);

    GLuint shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);
    glLinkProgram(shaderProgram);

    GLint success;
    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetProgramInfoLog(shaderProgram, 512, NULL, infoLog);
        std::cerr << "BLAD::PROGRAM::LINKOWANIE\n" << infoLog << std::endl;
    }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    return shaderProgram;
}

void ustawKamereMysz(GLint uniView, sf::Int64 time, sf::Window& window) {
    int centerX = window.getSize().x / 2;
    int centerY = window.getSize().y / 2;
    sf::Vector2i localPosition = sf::Mouse::getPosition(window);
    double xoffset = localPosition.x - centerX;
    double yoffset = localPosition.y - centerY;
    sf::Mouse::setPosition(sf::Vector2i(centerX, centerY), window);

    xoffset *= sensitivity;
    yoffset *= sensitivity;

    yaw += xoffset;
    pitch -= yoffset;

    if (pitch > 89.0f) pitch = 89.0f;
    if (pitch < -89.0f) pitch = -89.0f;

    glm::vec3 front;
    front.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    front.y = sin(glm::radians(pitch));
    front.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    cameraFront = glm::normalize(front);

    glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
    glUniformMatrix4fv(uniView, 1, GL_FALSE, glm::value_ptr(view));
}

void ustawKamereKlawisze(GLint uniView, sf::Int64 time) {
    float cameraSpeed = 0.000002f * time;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::W)) cameraPos += cameraSpeed * cameraFront;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::S)) cameraPos -= cameraSpeed * cameraFront;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A)) cameraPos -= glm::normalize(glm::cross(cameraFront, cameraUp)) * cameraSpeed;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) cameraPos += glm::normalize(glm::cross(cameraFront, cameraUp)) * cameraSpeed;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Space)) cameraPos += cameraSpeed * cameraUp;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::LShift)) cameraPos -= cameraSpeed * cameraUp;

    glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
    glUniformMatrix4fv(uniView, 1, GL_FALSE, glm::value_ptr(view));
}

void wyswietlSterowanie() {
    std::cout << "\n=== STEROWANIE OSWIETLENIEM ===" << std::endl;
    std::cout << "1-3: Wlacz/wylacz skladowe oswietlenia" << std::endl;
    std::cout << "  1 - Ambient (otoczenie)" << std::endl;
    std::cout << "  2 - Diffuse (rozproszone)" << std::endl;
    std::cout << "  3 - Specular (polysk)" << std::endl;
    std::cout << "\nQ/E: Zmniejsz/zwieksz moc Ambient" << std::endl;
    std::cout << "R/T: Zmniejsz/zwieksz moc Diffuse" << std::endl;
    std::cout << "Y/U: Zmniejsz/zwieksz moc Specular" << std::endl;
    std::cout << "I/O: Zmniejsz/zwieksz polysk (shininess)" << std::endl;
    std::cout << "\nStrzalki: Przesuń źródło światła" << std::endl;
    std::cout << "  Lewo/Prawo - os X" << std::endl;
    std::cout << "  Gora/Dol - os Y" << std::endl;
    std::cout << "  P/L - os Z" << std::endl;
    std::cout << "================================\n" << std::endl;
}

int main() {
    sf::ContextSettings settings;
    settings.depthBits = 24;
    settings.stencilBits = 8;
    settings.antialiasingLevel = 4;
    settings.majorVersion = 3;
    settings.minorVersion = 3;
    settings.attributeFlags = sf::ContextSettings::Core;

    sf::Window window(sf::VideoMode(800, 800), "OpenGL - Oswietlenie", sf::Style::Default, settings);
    window.setVerticalSyncEnabled(true);
    window.setActive(true);
    window.setMouseCursorGrabbed(true);
    window.setMouseCursorVisible(false);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cerr << "Nie udalo sie zainicjalizowac GLEW" << std::endl;
        return -1;
    }

    glEnable(GL_DEPTH_TEST);

    GLuint shaderProgram = createShaderProgram(vertexShaderSource, fragmentShaderSource);

    wyswietlSterowanie();

    // Wierzchołki kostki z normalnymi (dla oświetlenia)
    float vertices[] = {
        // Pozycje          // Normalne         // Tekstura UV
        // Tył
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f,
         0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f,
         0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f,
        -0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f,

        // Przód
        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  0.0f, 0.0f,
         0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  1.0f, 1.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  1.0f, 1.0f,
        -0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  0.0f, 0.0f,

        // Lewa
        -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
        -0.5f,  0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 1.0f,
        -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 0.0f,
        -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f,

        // Prawa
         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
         0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f,

        // Dół
        -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 1.0f,
         0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f,
         0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f,
        -0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 0.0f,
        -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f,

        // Góra
        -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f,
         0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 1.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f,
        -0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 0.0f,
        -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f
    };

    GLuint VBO, VAO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    // Atrybut 0: Pozycja (3 floaty)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // Atrybut 1: Normalna (3 floaty)
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    // Atrybut 2: Współrzędne tekstury (2 floaty)
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    // Ładowanie tekstury
    unsigned int texture1;
    glGenTextures(1, &texture1);
    glBindTexture(GL_TEXTURE_2D, texture1);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    int width, height, nrChannels;
    stbi_set_flip_vertically_on_load(true);

    unsigned char *data = stbi_load("wall.jpg", &width, &height, &nrChannels, 0);
    if (data)
    {
        GLenum format = (nrChannels == 4) ? GL_RGBA : GL_RGB;
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    else
    {
        std::cerr << "Failed to load texture" << std::endl;
    }
    stbi_image_free(data);

    glm::mat4 model = glm::mat4(1.0f);
    glm::mat4 proj = glm::perspective(glm::radians(45.0f), 800.0f / 800.0f, 0.1f, 100.0f);

    GLint modelLoc = glGetUniformLocation(shaderProgram, "model");
    GLint viewLoc  = glGetUniformLocation(shaderProgram, "view");
    GLint projLoc  = glGetUniformLocation(shaderProgram, "proj");
    GLint lightPosLoc = glGetUniformLocation(shaderProgram, "lightPos");
    GLint viewPosLoc = glGetUniformLocation(shaderProgram, "viewPos");
    GLint lightColorLoc = glGetUniformLocation(shaderProgram, "lightColor");

    GLint ambientEnabledLoc = glGetUniformLocation(shaderProgram, "ambientEnabled");
    GLint diffuseEnabledLoc = glGetUniformLocation(shaderProgram, "diffuseEnabled");
    GLint specularEnabledLoc = glGetUniformLocation(shaderProgram, "specularEnabled");

    GLint ambientStrengthLoc = glGetUniformLocation(shaderProgram, "ambientStrength");
    GLint diffuseStrengthLoc = glGetUniformLocation(shaderProgram, "diffuseStrength");
    GLint specularStrengthLoc = glGetUniformLocation(shaderProgram, "specularStrength");
    GLint shininessLoc = glGetUniformLocation(shaderProgram, "shininess");

    glUseProgram(shaderProgram);
    glUniform1i(glGetUniformLocation(shaderProgram, "texture1"), 0);

    sf::Clock clock;
    sf::Time time;
    sf::Clock fpsClock;
    int frameCount = 0;

    bool running = true;
    while (running)
    {
        time = clock.getElapsedTime();
        clock.restart();

        sf::Event event;
        while (window.pollEvent(event))
        {
            if (event.type == sf::Event::Closed) running = false;
            if (event.type == sf::Event::Resized)
            {
                glViewport(0, 0, event.size.width, event.size.height);
                proj = glm::perspective(glm::radians(45.0f), (float)event.size.width / (float)event.size.height, 0.1f, 100.0f);
            }
            if (event.type == sf::Event::MouseMoved) ustawKamereMysz(viewLoc, time.asMicroseconds(), window);
            if (event.type == sf::Event::KeyPressed) {
                if (event.key.code == sf::Keyboard::Escape) running = false;

                // Przełączanie składowych oświetlenia
                if (event.key.code == sf::Keyboard::Num1) {
                    ambientEnabled = !ambientEnabled;
                    std::cout << "Ambient: " << (ambientEnabled ? "ON" : "OFF") << std::endl;
                }
                if (event.key.code == sf::Keyboard::Num2) {
                    diffuseEnabled = !diffuseEnabled;
                    std::cout << "Diffuse: " << (diffuseEnabled ? "ON" : "OFF") << std::endl;
                }
                if (event.key.code == sf::Keyboard::Num3) {
                    specularEnabled = !specularEnabled;
                    std::cout << "Specular: " << (specularEnabled ? "ON" : "OFF") << std::endl;
                }

                // Regulacja mocy oświetlenia
                if (event.key.code == sf::Keyboard::Q) {
                    ambientStrength = std::max(0.0f, ambientStrength - 0.1f);
                    std::cout << "Ambient strength: " << ambientStrength << std::endl;
                }
                if (event.key.code == sf::Keyboard::E) {
                    ambientStrength = std::min(2.0f, ambientStrength + 0.1f);
                    std::cout << "Ambient strength: " << ambientStrength << std::endl;
                }
                if (event.key.code == sf::Keyboard::R) {
                    diffuseStrength = std::max(0.0f, diffuseStrength - 0.1f);
                    std::cout << "Diffuse strength: " << diffuseStrength << std::endl;
                }
                if (event.key.code == sf::Keyboard::T) {
                    diffuseStrength = std::min(2.0f, diffuseStrength + 0.1f);
                    std::cout << "Diffuse strength: " << diffuseStrength << std::endl;
                }
                if (event.key.code == sf::Keyboard::Y) {
                    specularStrength = std::max(0.0f, specularStrength - 0.1f);
                    std::cout << "Specular strength: " << specularStrength << std::endl;
                }
                if (event.key.code == sf::Keyboard::U) {
                    specularStrength = std::min(2.0f, specularStrength + 0.1f);
                    std::cout << "Specular strength: " << specularStrength << std::endl;
                }
                if (event.key.code == sf::Keyboard::I) {
                    shininess = std::max(2, shininess - 8);
                    std::cout << "Shininess: " << shininess << std::endl;
                }
                if (event.key.code == sf::Keyboard::O) {
                    shininess = std::min(256, shininess + 8);
                    std::cout << "Shininess: " << shininess << std::endl;
                }

                // Przesuwanie źródła światła
                if (event.key.code == sf::Keyboard::Left) lightPos.x -= 0.2f;
                if (event.key.code == sf::Keyboard::Right) lightPos.x += 0.2f;
                if (event.key.code == sf::Keyboard::Up) lightPos.y += 0.2f;
                if (event.key.code == sf::Keyboard::Down) lightPos.y -= 0.2f;
                if (event.key.code == sf::Keyboard::P) lightPos.z += 0.2f;
                if (event.key.code == sf::Keyboard::L) lightPos.z -= 0.2f;
            }
        }

        ustawKamereKlawisze(viewLoc, time.asMicroseconds());

        frameCount++;
        if (fpsClock.getElapsedTime().asSeconds() >= 1.0f)
        {
            std::ostringstream title;
            title << "OpenGL - Oswietlenie | FPS: " << frameCount
                  << " | A:" << ambientEnabled << " D:" << diffuseEnabled << " S:" << specularEnabled;
            window.setTitle(title.str());
            frameCount = 0;
            fpsClock.restart();
        }

        glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(shaderProgram);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture1);

        // Przekazywanie uniformów oświetlenia
        glUniform3fv(lightPosLoc, 1, glm::value_ptr(lightPos));
        glUniform3fv(viewPosLoc, 1, glm::value_ptr(cameraPos));
        glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));

        glUniform1i(ambientEnabledLoc, ambientEnabled);
        glUniform1i(diffuseEnabledLoc, diffuseEnabled);
        glUniform1i(specularEnabledLoc, specularEnabled);

        glUniform1f(ambientStrengthLoc, ambientStrength);
        glUniform1f(diffuseStrengthLoc, diffuseStrength);
        glUniform1f(specularStrengthLoc, specularStrength);
        glUniform1i(shininessLoc, shininess);

        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(projLoc, 1, GL_FALSE, glm::value_ptr(proj));

        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLES, 0, 36);

        window.display();
    }

    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteProgram(shaderProgram);

    return 0;
}
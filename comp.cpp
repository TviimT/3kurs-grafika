#define _CRT_SECURE_NO_WARNINGS
#ifdef UNICODE
#undef UNICODE
#endif
#include <sstream>
#include <array>
#include <windows.h>
#include <GL/glew.h>
#include <GL/glu.h>
#include <math.h>
#include <stdio.h>
#include <vector> 
#include <fstream>
#include <sstream>
#include <string> 
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "glu32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "glew32.lib")

HGLRC hRC = NULL;
HDC hDC = NULL;
HWND hWnd = NULL;
HINSTANCE hInstance;

// Шейдерные программы
GLuint shaderProgram = 0;
GLuint vertexShader = 0;
GLuint fragmentShader = 0;

// Uniform-переменные шейдеров
GLuint uModelViewMatrix;
GLuint uProjectionMatrix;
GLuint uNormalMatrix;
GLuint uLightPosition;
GLuint uLightColor;
GLuint uAmbientLight;
GLuint uTextureSampler;
GLuint uUseTexture;
GLuint uColor;
GLuint uIsScreen;  // Флаг для экрана монитора

// VAO и VBO для куба
GLuint cubeVAO = 0;
GLuint cubeVBO = 0;
GLuint cubeEBO = 0;

// Размер стандартной клавиши
const float KEY_WIDTH = 30.0f;
const float KEY_HEIGHT = 5.0f;
const float KEY_DEPTH = 20.0f;

// Глобальные переменные для камеры
GLfloat cam_x = 600.0f;
GLfloat cam_y = 400.0f;
GLfloat cam_z = -700.0f;
GLfloat cam_yaw = -60.0f;
GLfloat cam_pitch = -60.0f;
GLfloat cam_speed = 1.0f;
GLfloat rot_speed = 0.1f;

// Координаты начала клавиатуры
const float START_X = -240.0f;
const float START_Z = -70.0f;
const float ROW_OFFSET = 30.0f;

// Состояние клавиш
bool keyStates[256];
bool keys[256];
bool active = TRUE;

// Текстуры
GLuint floorTexture = 0;
GLuint mousepadTexture = 0;
GLuint tableTexture = 0;

// Для модели монитора
GLuint monitorDisplayList = 0;
bool monitorLoaded = false;
GLuint mouseDisplayList = 0;
bool mouseLoaded = false;
struct OBJVertex {
    float x, y, z;
};

struct OBJNormal {
    float x, y, z;
};

struct OBJTexCoord {
    float u, v;
};

struct OBJFace {
    int v[3], vt[3], vn[3];
};

std::vector<OBJVertex> monitorVertices;
std::vector<OBJNormal> monitorNormals;
std::vector<OBJTexCoord> monitorTexCoords;
std::vector<OBJFace> monitorFaces;
std::vector<OBJVertex> mouseVertices;
std::vector<OBJNormal> mouseNormals;
std::vector<OBJTexCoord> mouseTexCoords;
std::vector<OBJFace> mouseFaces;

// Прототипы функций
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
void DrawCube(float size);
BOOL LoadBMPTexture(const char* filename, GLuint* textureID);
void DrawTable();
void DrawKeyboard();
void DrawGLScene();
GLvoid ReSizeGLScene(GLsizei width, GLsizei height);
int InitGL();
void KillGLWindow();
BOOL CreateGLWindow(const char* title, int width, int height, int bits, bool fullscreenflag);
bool LoadMouseOBJ(const char* filename);
void CreateMouseDisplayList();
void DrawMouse();
void DrawMousepad();
bool LoadOBJModel(const char* filename);
void CreateMonitorDisplayList();
void DrawMonitor();
void DrawMonitorScreen();
void DrawFloor();

// ========== ШЕЙДЕРНЫЕ ФУНКЦИИ ==========

// Чтение файла шейдера
char* ReadShaderFile(const char* filename) {
    FILE* file = fopen(filename, "rb");
    if (!file) {
        MessageBoxA(NULL, "Cannot open shader file", "Error", MB_OK | MB_ICONERROR);
        return NULL;
    }

    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    fseek(file, 0, SEEK_SET);

    char* content = new char[length + 1];
    fread(content, 1, length, file);
    content[length] = '\0';

    fclose(file);
    return content;
}

// Компиляция шейдера
GLuint CompileShader(GLenum shaderType, const char* source) {
    GLuint shader = glCreateShader(shaderType);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);

    GLint success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetShaderInfoLog(shader, 512, NULL, infoLog);
        MessageBoxA(NULL, infoLog, "Shader Compilation Failed", MB_OK | MB_ICONERROR);
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

// Создание шейдерной программы
GLuint CreateShaderProgram() {
    // Вершинный шейдер
    const char* vertexShaderSource = R"(
        #version 330 core
        layout(location = 0) in vec3 aPos;
        layout(location = 1) in vec3 aNormal;
        layout(location = 2) in vec2 aTexCoord;
        
        out vec3 FragPos;
        out vec3 Normal;
        out vec2 TexCoord;
        
        uniform mat4 modelView;
        uniform mat4 projection;
        uniform mat3 normalMatrix;
        
        void main() {
            FragPos = vec3(modelView * vec4(aPos, 1.0));
            Normal = normalMatrix * aNormal;
            TexCoord = aTexCoord;
            gl_Position = projection * vec4(FragPos, 1.0);
        }
    )";

    // Фрагментный шейдер
    const char* fragmentShaderSource = R"(
        #version 330 core
        in vec3 FragPos;
        in vec3 Normal;
        in vec2 TexCoord;
        
        out vec4 FragColor;
        
        uniform vec3 lightPos;
        uniform vec3 lightColor;
        uniform vec3 ambientLight;
        uniform vec4 objectColor;
        uniform sampler2D textureSampler;
        uniform bool useTexture;
        uniform bool isScreen;
        
        void main() {
            if (isScreen) {
                // Специальный шейдер для экрана монитора
                vec2 uv = TexCoord * 2.0 - 1.0;
                float dist = length(uv);
                float vignette = 1.0 - dist * 0.3;
                
                vec3 screenColor = vec3(0.0, 0.2, 0.8) * vignette;
                screenColor += vec3(0.0, 0.4, 1.0) * (1.0 - uv.y) * 0.5;
                
                // Добавляем синий градиент
                float gradient = 1.0 - TexCoord.y;
                screenColor = mix(vec3(0.0, 0.2, 0.8), vec3(0.0, 0.4, 1.0), gradient);
                
                // Добавляем лёгкую рябь
                float time = 0.0; // Можно добавить uniform time для анимации
                float ripple = sin(uv.x * 20.0 + time) * 0.02;
                screenColor += vec3(0.1, 0.2, 0.3) * ripple;
                
                FragColor = vec4(screenColor, 0.9);
                return;
            }
            
            vec3 norm = normalize(Normal);
            vec3 lightDir = normalize(lightPos - FragPos);
            
            // Диффузное освещение
            float diff = max(dot(norm, lightDir), 0.0);
            vec3 diffuse = lightColor * diff;
            
            // Спекулярное освещение
            vec3 viewDir = normalize(-FragPos);
            vec3 reflectDir = reflect(-lightDir, norm);
            float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
            vec3 specular = lightColor * spec * 0.5;
            
            vec3 result;
            if (useTexture) {
                vec4 texColor = texture(textureSampler, TexCoord);
                result = (ambientLight + diffuse + specular) * texColor.rgb;
            } else {
                result = (ambientLight + diffuse + specular) * objectColor.rgb;
            }
            
            FragColor = vec4(result, objectColor.a);
        }
    )";

    // Компилируем шейдеры
    vertexShader = CompileShader(GL_VERTEX_SHADER, vertexShaderSource);
    fragmentShader = CompileShader(GL_FRAGMENT_SHADER, fragmentShaderSource);

    if (!vertexShader || !fragmentShader) {
        return 0;
    }

    // Создаём программу
    shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);
    glLinkProgram(shaderProgram);

    GLint success;
    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetProgramInfoLog(shaderProgram, 512, NULL, infoLog);
        MessageBoxA(NULL, infoLog, "Shader Program Linking Failed", MB_OK | MB_ICONERROR);
        return 0;
    }

    // Получаем uniform-локации
    uModelViewMatrix = glGetUniformLocation(shaderProgram, "modelView");
    uProjectionMatrix = glGetUniformLocation(shaderProgram, "projection");
    uNormalMatrix = glGetUniformLocation(shaderProgram, "normalMatrix");
    uLightPosition = glGetUniformLocation(shaderProgram, "lightPos");
    uLightColor = glGetUniformLocation(shaderProgram, "lightColor");
    uAmbientLight = glGetUniformLocation(shaderProgram, "ambientLight");
    uTextureSampler = glGetUniformLocation(shaderProgram, "textureSampler");
    uUseTexture = glGetUniformLocation(shaderProgram, "useTexture");
    uColor = glGetUniformLocation(shaderProgram, "objectColor");
    uIsScreen = glGetUniformLocation(shaderProgram, "isScreen");

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return shaderProgram;
}

// Создание геометрии куба для шейдеров
void CreateCubeGeometry() {
    // Вершины куба с нормалями и текстурными координатами
    float vertices[] = {
        // Позиции           // Нормали           // Текстурные координаты
        // Передняя грань
        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  0.0f, 0.0f,
         0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  1.0f, 1.0f,
        -0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  0.0f, 1.0f,

        // Задняя грань
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 0.0f,
        -0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f,
         0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 1.0f,
         0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f,

         // Левая грань
         -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 0.0f,
         -0.5f, -0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
         -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 1.0f,
         -0.5f,  0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f,

         // Правая грань
          0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
          0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 1.0f,
          0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
          0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 0.0f,

          // Верхняя грань
          -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 0.0f,
          -0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f,
           0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 1.0f,
           0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f,

           // Нижняя грань
           -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f,
            0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 0.0f,
            0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f,
           -0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 1.0f
    };

    unsigned int indices[] = {
        0, 1, 2, 2, 3, 0,      // Передняя грань
        4, 5, 6, 6, 7, 4,      // Задняя грань
        8, 9, 10, 10, 11, 8,   // Левая грань
        12, 13, 14, 14, 15, 12, // Правая грань
        16, 17, 18, 18, 19, 16, // Верхняя грань
        20, 21, 22, 22, 23, 20  // Нижняя грань
    };

    glGenVertexArrays(1, &cubeVAO);
    glGenBuffers(1, &cubeVBO);
    glGenBuffers(1, &cubeEBO);

    glBindVertexArray(cubeVAO);

    glBindBuffer(GL_ARRAY_BUFFER, cubeVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, cubeEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    // Атрибут позиции
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // Атрибут нормали
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    // Атрибут текстурных координат
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);
}

// Функция для рисования куба через шейдеры
void DrawCube(float size) {
    float s = size / 2.0f;

    glBegin(GL_QUADS);

    // Передняя грань
    glNormal3f(0.0f, 0.0f, 1.0f);
    glVertex3f(-s, -s, s);
    glVertex3f(s, -s, s);
    glVertex3f(s, s, s);
    glVertex3f(-s, s, s);

    // Задняя грань
    glNormal3f(0.0f, 0.0f, -1.0f);
    glVertex3f(-s, -s, -s);
    glVertex3f(-s, s, -s);
    glVertex3f(s, s, -s);
    glVertex3f(s, -s, -s);

    // Верхняя грань
    glNormal3f(0.0f, 1.0f, 0.0f);
    glVertex3f(-s, s, -s);
    glVertex3f(-s, s, s);
    glVertex3f(s, s, s);
    glVertex3f(s, s, -s);

    // Нижняя грань
    glNormal3f(0.0f, -1.0f, 0.0f);
    glVertex3f(-s, -s, -s);
    glVertex3f(s, -s, -s);
    glVertex3f(s, -s, s);
    glVertex3f(-s, -s, s);

    // Правая грань
    glNormal3f(1.0f, 0.0f, 0.0f);
    glVertex3f(s, -s, -s);
    glVertex3f(s, s, -s);
    glVertex3f(s, s, s);
    glVertex3f(s, -s, s);

    // Левая грань
    glNormal3f(-1.0f, 0.0f, 0.0f);
    glVertex3f(-s, -s, -s);
    glVertex3f(-s, -s, s);
    glVertex3f(-s, s, s);
    glVertex3f(-s, s, -s);

    glEnd();
}

// ========== ОСНОВНЫЕ ФУНКЦИИ РЕНДЕРИНГА ==========

// Функция для рисования стола через шейдеры
void DrawTable() {
    glUseProgram(shaderProgram); // Включаем шейдер

    // Устанавливаем параметры освещения
    glUniform3f(uLightPosition, 700.0f, 700.0f, 700.0f);
    glUniform3f(uLightColor, 1.0f, 1.0f, 1.0f);
    glUniform3f(uAmbientLight, 0.3f, 0.3f, 0.3f);
    glUniform1i(uIsScreen, 0);

    glPushMatrix();
    glTranslatef(0.0f, -250.0f, 0.0f);

    // Получаем текущие матрицы
    GLfloat modelView[16];
    GLfloat projection[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, modelView);
    glGetFloatv(GL_PROJECTION_MATRIX, projection);

    // Вычисляем матрицу нормалей
    GLfloat normalMat[9];
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            normalMat[i * 3 + j] = modelView[i * 4 + j];
        }
    }

    // Передаём матрицы в шейдер
    glUniformMatrix4fv(uModelViewMatrix, 1, GL_FALSE, modelView);
    glUniformMatrix4fv(uProjectionMatrix, 1, GL_FALSE, projection);
    glUniformMatrix3fv(uNormalMatrix, 1, GL_FALSE, normalMat);

    glBindVertexArray(cubeVAO);

    // --- НОЖКИ СТОЛА ---
    glUniform4f(uColor, 0.6f, 0.4f, 0.2f, 1.0f); // Деревянный цвет
    glUniform1i(uUseTexture, 0); // Без текстуры

    // передняя левая
    glPushMatrix();
    glTranslatef(-300.0f, -150.0f, 200.0f);
    glScalef(50.0f, 280.0f, 50.0f);

    // Обновляем матрицы для этой ножки
    glGetFloatv(GL_MODELVIEW_MATRIX, modelView);
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            normalMat[i * 3 + j] = modelView[i * 4 + j];
        }
    }
    glUniformMatrix4fv(uModelViewMatrix, 1, GL_FALSE, modelView);
    glUniformMatrix3fv(uNormalMatrix, 1, GL_FALSE, normalMat);

    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, 0);
    glPopMatrix();

    // передняя правая
    glPushMatrix();
    glTranslatef(300.0f, -150.0f, 200.0f);
    glScalef(50.0f, 280.0f, 50.0f);

    glGetFloatv(GL_MODELVIEW_MATRIX, modelView);
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            normalMat[i * 3 + j] = modelView[i * 4 + j];
        }
    }
    glUniformMatrix4fv(uModelViewMatrix, 1, GL_FALSE, modelView);
    glUniformMatrix3fv(uNormalMatrix, 1, GL_FALSE, normalMat);

    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, 0);
    glPopMatrix();

    // задняя левая
    glPushMatrix();
    glTranslatef(-300.0f, -150.0f, -200.0f);
    glScalef(50.0f, 280.0f, 50.0f);

    glGetFloatv(GL_MODELVIEW_MATRIX, modelView);
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            normalMat[i * 3 + j] = modelView[i * 4 + j];
        }
    }
    glUniformMatrix4fv(uModelViewMatrix, 1, GL_FALSE, modelView);
    glUniformMatrix3fv(uNormalMatrix, 1, GL_FALSE, normalMat);

    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, 0);
    glPopMatrix();

    // задняя правая
    glPushMatrix();
    glTranslatef(300.0f, -150.0f, -200.0f);
    glScalef(50.0f, 280.0f, 50.0f);

    glGetFloatv(GL_MODELVIEW_MATRIX, modelView);
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            normalMat[i * 3 + j] = modelView[i * 4 + j];
        }
    }
    glUniformMatrix4fv(uModelViewMatrix, 1, GL_FALSE, modelView);
    glUniformMatrix3fv(uNormalMatrix, 1, GL_FALSE, normalMat);

    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, 0);
    glPopMatrix();

    // --- СТОЛЕШНИЦА С ТЕКСТУРОЙ ---
    glUniform4f(uColor, 1.0f, 1.0f, 1.0f, 1.0f); // Белый цвет для правильного смешивания
    glUniform1i(uUseTexture, 1); // Включаем текстуру

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tableTexture);
    glUniform1i(uTextureSampler, 0);

    glPushMatrix();
    glTranslatef(0.0f, 10.0f, 0.0f); // Поднимаем над ножками
    glScalef(900.0f, 20.0f, 500.0f);

    // Обновляем матрицы для столешницы
    glGetFloatv(GL_MODELVIEW_MATRIX, modelView);
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            normalMat[i * 3 + j] = modelView[i * 4 + j];
        }
    }
    glUniformMatrix4fv(uModelViewMatrix, 1, GL_FALSE, modelView);
    glUniformMatrix3fv(uNormalMatrix, 1, GL_FALSE, normalMat);

    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, 0);
    glPopMatrix();

    glBindVertexArray(0);
    glUseProgram(0);
    glPopMatrix();
}
// Функция для рисования клавиатуры через шейдеры
void DrawKeyboard() {
    const float normalKeyWidth = 18.0f;
    const float normalKeyHeight = 5.0f;
    const float normalKeyDepth = 15.0f;
    const float offsetPressed = -2.0f;

    // Материалы для разных типов клавиш
    GLfloat key_ambient[] = { 0.2f, 0.2f, 0.2f, 1.0f };
    GLfloat key_diffuse[] = { 0.8f, 0.8f, 0.8f, 1.0f };
    GLfloat key_specular[] = { 0.5f, 0.5f, 0.5f, 1.0f };

    GLfloat key_ambient1[] = { 0.3f, 0.3f, 0.2f, 1.0f };
    GLfloat key_diffuse1[] = { 1.0f, 1.0f, 0.0f, 1.0f };
    glPushMatrix();
    glTranslatef(150.0f, -220.0f, -100.0f);
    // --- РИСУЕМ КОРПУС КЛАВИАТУРЫ ---
    glColor3f(0.2f, 0.2f, 0.2f);
    // Размеры корпуса: 450x20x150 (реальные пропорции)
    glPushMatrix();
    glScalef(330.0f, 20.0f, 110.0f);
    DrawCube(1.0f);
    glPopMatrix();
    float startX = 225.0f - 70.0f;
    float startY = 12.5f;
    float startZ = 75.0f - 35.0f;
    float offsetX = normalKeyWidth + 4;
    float yoKeyWidth = normalKeyWidth * 0.75f;

    // Для обычных клавиш (буквы, цифры):
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 10.0f);
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, key_ambient1);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, key_diffuse1);
    //===КЛАВИШИ ПЕРВОГО РЯДА===
    // Ё
    glPushMatrix();
    float offsetY = 0.0f;
    if (keyStates['`']) offsetY = offsetPressed;
    glTranslatef(startX - (normalKeyWidth - yoKeyWidth) + 2, startY + offsetY, startZ);
    glScalef(yoKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // 1
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['1']) offsetY = offsetPressed;
    glTranslatef(startX - offsetX, startY + offsetY, startZ);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // 2
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['2']) offsetY = offsetPressed;
    glTranslatef(startX - 2 * offsetX, startY + offsetY, startZ);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // 3
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['3']) offsetY = offsetPressed;
    glTranslatef(startX - 3 * offsetX, startY + offsetY, startZ);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // 4
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['4']) offsetY = offsetPressed;
    glTranslatef(startX - 4 * offsetX, startY + offsetY, startZ);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // 5
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['5']) offsetY = offsetPressed;
    glTranslatef(startX - 5 * offsetX, startY + offsetY, startZ);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // 6
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['6']) offsetY = offsetPressed;
    glTranslatef(startX - 6 * offsetX, startY + offsetY, startZ);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // 7
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['7']) offsetY = offsetPressed;
    glTranslatef(startX - 7 * offsetX, startY + offsetY, startZ);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // 8
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['8']) offsetY = offsetPressed;
    glTranslatef(startX - 8 * offsetX, startY + offsetY, startZ);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // 9
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['9']) offsetY = offsetPressed;
    glTranslatef(startX - 9 * offsetX, startY + offsetY, startZ);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // 0
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['0']) offsetY = offsetPressed;
    glTranslatef(startX - 10 * offsetX, startY + offsetY, startZ);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // -
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['-']) offsetY = offsetPressed;
    glTranslatef(startX - 11 * offsetX, startY + offsetY, startZ);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // =
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['=']) offsetY = offsetPressed;
    glTranslatef(startX - 12 * offsetX, startY + offsetY, startZ);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // Backspace
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_BACK]) offsetY = offsetPressed;
    glTranslatef(startX - 13 * offsetX - 9, startY + offsetY, startZ);
    glScalef(normalKeyWidth * 2.0f, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();
    // === КЛАВИШИ ВТОРОГО РЯДА ===
    // Tab
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_TAB]) offsetY = offsetPressed;
    glTranslatef(startX - 7, startY + offsetY, startZ - 19);
    glScalef(normalKeyWidth * 1.3f, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // Q
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['Q']) offsetY = offsetPressed;
    glTranslatef(startX - 32.0f, startY + offsetY, startZ - 19);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // W (в минус от Q)
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['W']) offsetY = offsetPressed;
    glTranslatef(startX - 54.0f, startY + offsetY, startZ - 19);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // E
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['E']) offsetY = offsetPressed;
    glTranslatef(startX - 76.0f, startY + offsetY, startZ - 19);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // R
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['R']) offsetY = offsetPressed;
    glTranslatef(startX - 98.0f, startY + offsetY, startZ - 19);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // T
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['T']) offsetY = offsetPressed;
    glTranslatef(startX - 120.0f, startY + offsetY, startZ - 19);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // Y
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['Y']) offsetY = offsetPressed;
    glTranslatef(startX - 142.0f, startY + offsetY, startZ - 19);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // U
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['U']) offsetY = offsetPressed;
    glTranslatef(startX - 164.0f, startY + offsetY, startZ - 19);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // I
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['I']) offsetY = offsetPressed;
    glTranslatef(startX - 186.0f, startY + offsetY, startZ - 19);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // O
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['O']) offsetY = offsetPressed;
    glTranslatef(startX - 208.0f, startY + offsetY, startZ - 19);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // P
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['P']) offsetY = offsetPressed;
    glTranslatef(startX - 230.0f, startY + offsetY, startZ - 19);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // [{
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['[']) offsetY = offsetPressed;
    glTranslatef(startX - 252.0f, startY + offsetY, startZ - 19);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // ]}
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[']']) offsetY = offsetPressed;
    glTranslatef(startX - 274.0f, startY + offsetY, startZ - 19);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // обратный слеш
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['\\']) offsetY = offsetPressed;
    glTranslatef(startX - 300.0f, startY + offsetY, startZ - 19);
    glScalef(normalKeyWidth * 1.4f, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();
    // === КЛАВИШИ ТРЕТЬЕГО РЯДА ===
    // Caps Lock
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_CAPITAL]) offsetY = offsetPressed;
    glTranslatef(startX - 11.0f, startY + offsetY, startZ - 38);
    glScalef(normalKeyWidth * 1.7f, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // A
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['A']) offsetY = offsetPressed;
    glTranslatef(startX - 40.0f, startY + offsetY, startZ - 38);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // S
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['S']) offsetY = offsetPressed;
    glTranslatef(startX - 62.0f, startY + offsetY, startZ - 38);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // D
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['D']) offsetY = offsetPressed;
    glTranslatef(startX - 84.0f, startY + offsetY, startZ - 38);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // F
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['F']) offsetY = offsetPressed;
    glTranslatef(startX - 106.0f, startY + offsetY, startZ - 38);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // G
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['G']) offsetY = offsetPressed;
    glTranslatef(startX - 128.0f, startY + offsetY, startZ - 38);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // H
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['H']) offsetY = offsetPressed;
    glTranslatef(startX - 150.0f, startY + offsetY, startZ - 38);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // J
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['J']) offsetY = offsetPressed;
    glTranslatef(startX - 172.0f, startY + offsetY, startZ - 38);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // K
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['K']) offsetY = offsetPressed;
    glTranslatef(startX - 194.0f, startY + offsetY, startZ - 38);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // L
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['L']) offsetY = offsetPressed;
    glTranslatef(startX - 216.0f, startY + offsetY, startZ - 38);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // ;
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[';']) offsetY = offsetPressed;
    glTranslatef(startX - 238.0f, startY + offsetY, startZ - 38);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // '
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['\'']) offsetY = offsetPressed;
    glTranslatef(startX - 260.0f, startY + offsetY, startZ - 38);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // Enter
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_RETURN]) offsetY = offsetPressed;
    glTranslatef(startX - 293.0f, startY + offsetY, startZ - 38);
    glScalef(normalKeyWidth * 2.2f, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();
    // === КЛАВИШИ ЧЕТВЁРТОГО РЯДА ===
    // Left Shift
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_LSHIFT]) offsetY = offsetPressed;
    glTranslatef(startX - 17.0f, startY + offsetY, startZ - 57);
    glScalef(normalKeyWidth * 2.3f, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // Z
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['Z']) offsetY = offsetPressed;
    glTranslatef(startX - 51.0f, startY + offsetY, startZ - 57);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // X
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['X']) offsetY = offsetPressed;
    glTranslatef(startX - 73.0f, startY + offsetY, startZ - 57);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // C
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['C']) offsetY = offsetPressed;
    glTranslatef(startX - 95.0f, startY + offsetY, startZ - 57);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // V
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['V']) offsetY = offsetPressed;
    glTranslatef(startX - 117.0f, startY + offsetY, startZ - 57);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // B
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['B']) offsetY = offsetPressed;
    glTranslatef(startX - 139.0f, startY + offsetY, startZ - 57);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // N
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['N']) offsetY = offsetPressed;
    glTranslatef(startX - 161.0f, startY + offsetY, startZ - 57);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // M
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['M']) offsetY = offsetPressed;
    glTranslatef(startX - 183.0f, startY + offsetY, startZ - 57);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // ,
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[',']) offsetY = offsetPressed;
    glTranslatef(startX - 205.0f, startY + offsetY, startZ - 57);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // .
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['.']) offsetY = offsetPressed;
    glTranslatef(startX - 227.0f, startY + offsetY, startZ - 57);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // /
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates['/']) offsetY = offsetPressed;
    glTranslatef(startX - 249.0f, startY + offsetY, startZ - 57);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // Right Shift
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_RSHIFT]) offsetY = offsetPressed;
    glTranslatef(startX - 288.0f, startY + offsetY, startZ - 57);
    glScalef(normalKeyWidth * 2.8f, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();
    // === КЛАВИШИ ПЯТОГО РЯДА ===
    // Left Ctrl
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_LCONTROL]) offsetY = offsetPressed;
    glTranslatef(startX - 6.0f, startY + offsetY, startZ - 76);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // Fn (условно)
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_F1]) offsetY = offsetPressed; // Условно, если F1 — это Fn
    glTranslatef(startX - 28.0f, startY + offsetY, startZ - 76);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // Left Windows
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_LWIN]) offsetY = offsetPressed;
    glTranslatef(startX - 50.0f, startY + offsetY, startZ - 76);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // Left Alt
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_LMENU]) offsetY = offsetPressed;
    glTranslatef(startX - 72.0f, startY + offsetY, startZ - 76);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // Space
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_SPACE]) offsetY = offsetPressed;
    glTranslatef(startX - 139.0f, startY + offsetY, startZ - 76);
    glScalef(normalKeyWidth * 5.9f, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // Right Alt
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_RMENU]) offsetY = offsetPressed;
    glTranslatef(startX - 205.0f, startY + offsetY, startZ - 76);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // Right Ctrl
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_RCONTROL]) offsetY = offsetPressed;
    glTranslatef(startX - 227.0f, startY + offsetY, startZ - 76);
    glScalef(normalKeyWidth, normalKeyHeight, normalKeyDepth);
    DrawCube(1.0f);
    glPopMatrix();

    // Left Arrow
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_LEFT]) offsetY = offsetPressed;
    glTranslatef(startX - 250.0f, startY + offsetY, startZ - 80);
    glScalef(normalKeyWidth * 1.2f, normalKeyHeight, 7.0f);
    DrawCube(1.0f);
    glPopMatrix();

    // Down Arrow
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_DOWN]) offsetY = offsetPressed;
    glTranslatef(startX - 276.0f, startY + offsetY, startZ - 80);
    glScalef(normalKeyWidth * 1.2f, normalKeyHeight, 7.0f);
    DrawCube(1.0f);
    glPopMatrix();

    // Right Arrow
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_RIGHT]) offsetY = offsetPressed;
    glTranslatef(startX - 302.0f, startY + offsetY, startZ - 80);
    glScalef(normalKeyWidth * 1.2f, normalKeyHeight, 7.0f);
    DrawCube(1.0f);
    glPopMatrix();

    // Up Arrow
    glPushMatrix();
    offsetY = 0.0f;
    if (keyStates[VK_UP]) offsetY = offsetPressed;
    glTranslatef(startX - 276.0f, startY + offsetY, startZ - 72);
    glScalef(normalKeyWidth * 1.2f, normalKeyHeight, 7.0f);
    DrawCube(1.0f);
    glPopMatrix();

    glPopMatrix();
}
// Функция для рисования пола через шейдеры
void DrawFloor() {
    glUseProgram(shaderProgram);

    // Устанавливаем параметры освещения
    glUniform3f(uLightPosition, 700.0f, 700.0f, 700.0f);
    glUniform3f(uLightColor, 1.0f, 1.0f, 1.0f);
    glUniform3f(uAmbientLight, 0.3f, 0.3f, 0.3f);

    // Используем текстуру
    glUniform1i(uUseTexture, 1);
    glUniform4f(uColor, 1.0f, 1.0f, 1.0f, 1.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, floorTexture);
    glUniform1i(uTextureSampler, 0);
    glUniform1i(uIsScreen, 0);

    // Получаем текущие матрицы
    GLfloat modelView[16];
    GLfloat projection[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, modelView);
    glGetFloatv(GL_PROJECTION_MATRIX, projection);

    // Вычисляем матрицу нормалей
    GLfloat normalMat[9];
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            normalMat[i * 3 + j] = modelView[i * 4 + j];
        }
    }

    // Передаём матрицы в шейдер
    glUniformMatrix4fv(uModelViewMatrix, 1, GL_FALSE, modelView);
    glUniformMatrix4fv(uProjectionMatrix, 1, GL_FALSE, projection);
    glUniformMatrix3fv(uNormalMatrix, 1, GL_FALSE, normalMat);

    // Создаём VAO для пола (большой квадрат)
    static GLuint floorVAO = 0;
    static GLuint floorVBO = 0;

    if (floorVAO == 0) {
        float floorVertices[] = {
            // Позиции           // Нормали           // Текстурные координаты
            -1000.0f, -500.0f, -500.0f,  0.0f, 1.0f, 0.0f,  0.0f, 0.0f,
             1000.0f, -500.0f, -500.0f,  0.0f, 1.0f, 0.0f,  10.0f, 0.0f,
             1000.0f, -500.0f,  500.0f,  0.0f, 1.0f, 0.0f,  10.0f, 10.0f,
            -1000.0f, -500.0f,  500.0f,  0.0f, 1.0f, 0.0f,  0.0f, 10.0f
        };

        unsigned int floorIndices[] = {
            0, 1, 2, 2, 3, 0
        };

        glGenVertexArrays(1, &floorVAO);
        glGenBuffers(1, &floorVBO);
        GLuint floorEBO;
        glGenBuffers(1, &floorEBO);

        glBindVertexArray(floorVAO);

        glBindBuffer(GL_ARRAY_BUFFER, floorVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(floorVertices), floorVertices, GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, floorEBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(floorIndices), floorIndices, GL_STATIC_DRAW);

        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);

        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
        glEnableVertexAttribArray(2);

        glBindVertexArray(0);
    }

    // Рисуем пол
    glBindVertexArray(floorVAO);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);

    glUseProgram(0);
}
void DrawMonitorScreen() {
    if (!monitorVertices.empty()) {
        float minX = 1000, maxX = -1000;
        float minY = 1000, maxY = -1000;
        float minZ = 1000, maxZ = -1000;

        for (const auto& v : monitorVertices) {
            if (v.x < minX) minX = v.x;
            if (v.x > maxX) maxX = v.x;
            if (v.y < minY) minY = v.y;
            if (v.y > maxY) maxY = v.y;
            if (v.z < minZ) minZ = v.z;
            if (v.z > maxZ) maxZ = v.z;
        }

        // Размеры экрана
        float screenWidth = (maxX - minX) * 0.9f;
        float screenHeight = (maxY - minY) * 0.71f;
        float screenCenterX = (minX + maxX) / 2.0f;
        float screenCenterY = (minY + maxY) / 2.0f;
        float screenDepth = maxZ;

        glUseProgram(shaderProgram);
        glUniform1i(uIsScreen, 1);
        GLfloat modelView[16];
        GLfloat projection[16];
        glGetFloatv(GL_MODELVIEW_MATRIX, modelView);
        glGetFloatv(GL_PROJECTION_MATRIX, projection);
        glUniformMatrix4fv(uModelViewMatrix, 1, GL_FALSE, modelView);
        glUniformMatrix4fv(uProjectionMatrix, 1, GL_FALSE, projection);
        static GLuint screenVAO = 0;

        if (screenVAO == 0) {
            GLuint screenVBO, screenEBO;
            glGenVertexArrays(1, &screenVAO);
            glGenBuffers(1, &screenVBO);
            glGenBuffers(1, &screenEBO);

            float vertices[] = {
                screenCenterX - screenWidth / 2, screenCenterY + screenHeight / 2, screenDepth,  0.0f, 0.0f, 1.0f,  0.0f, 1.0f,
                screenCenterX + screenWidth / 2, screenCenterY + screenHeight / 2, screenDepth,  0.0f, 0.0f, 1.0f,  1.0f, 1.0f,
                screenCenterX + screenWidth / 2, screenCenterY - screenHeight / 2, screenDepth,  0.0f, 0.0f, 1.0f,  1.0f, 0.0f,
                screenCenterX - screenWidth / 2, screenCenterY - screenHeight / 2, screenDepth,  0.0f, 0.0f, 1.0f,  0.0f, 0.0f
            };

            unsigned int indices[] = {
                0, 1, 2, 2, 3, 0
            };

            glBindVertexArray(screenVAO);

            glBindBuffer(GL_ARRAY_BUFFER, screenVBO);
            glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, screenEBO);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);

            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
            glEnableVertexAttribArray(1);

            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
            glEnableVertexAttribArray(2);

            glBindVertexArray(0);
        }
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glBindVertexArray(screenVAO);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);

        glDisable(GL_BLEND);
        glUniform1i(uIsScreen, 0);
        glUseProgram(0);
    }
}
void DrawGLScene() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    // === УПРАВЛЕНИЕ КАМЕРОЙ ===
    if (keys[VK_LEFT]) {
        cam_yaw += rot_speed;
    }
    if (keys[VK_RIGHT]) {
        cam_yaw -= rot_speed;
    }
    if (keys[VK_UP]) {
        cam_pitch += rot_speed;
        if (cam_pitch > 89.0f) cam_pitch = 89.0f;
    }
    if (keys[VK_DOWN]) {
        cam_pitch -= rot_speed;
        if (cam_pitch < -89.0f) cam_pitch = -89.0f;
    }

    // Движение вперёд/назад
    if (keys[VK_SPACE] && !keys[VK_CONTROL]) {
        cam_x += sin(cam_yaw * 3.14159f / 180.0f) * cam_speed;
        cam_z += cos(cam_yaw * 3.14159f / 180.0f) * cam_speed;
    }
    if (keys[VK_SPACE] && keys[VK_CONTROL]) {
        cam_x -= sin(cam_yaw * 3.14159f / 180.0f) * cam_speed;
        cam_z -= cos(cam_yaw * 3.14159f / 180.0f) * cam_speed;
    }

    // === УСТАНОВКА КАМЕРЫ ===
    GLfloat yaw_rad = cam_yaw * 3.14159f / 180.0f;
    GLfloat pitch_rad = cam_pitch * 3.14159f / 180.0f;

    GLfloat forward_x = sin(yaw_rad);
    GLfloat forward_z = cos(yaw_rad);
    GLfloat forward_y = tan(pitch_rad);

    GLfloat look_at_x = cam_x + forward_x;
    GLfloat look_at_y = cam_y + forward_y;
    GLfloat look_at_z = cam_z + forward_z;

    gluLookAt(
        cam_x, cam_y, cam_z,
        look_at_x, look_at_y, look_at_z,
        0.0f, 1.0f, 0.0f
    );

    // === РИСОВАНИЕ ОБЪЕКТОВ ===
    DrawFloor();
    DrawTable();
    DrawKeyboard();
    DrawMouse();
    DrawMousepad();

    // Рисуем монитор
    if (monitorLoaded) {
        glPushMatrix();
        glTranslatef(100.0f, -70.0f, 150.0f);
        glScalef(100.0f, 100.0f, 100.0f);
        glRotatef(180.0f, 0.0f, 1.0f, 0.0f);

        if (monitorDisplayList != 0) {
            glCallList(monitorDisplayList);

            // Экран
            glPushMatrix();
            glTranslatef(0.0f, 0.25f, -0.84f);
            DrawMonitorScreen();
            glPopMatrix();
        }

        glPopMatrix();
    }

    SwapBuffers(hDC);
}
int InitGL() {
    GLenum err = glewInit();
    if (err != GLEW_OK) {
        MessageBoxA(NULL, (char*)glewGetErrorString(err), "GLEW Initialization Failed", MB_OK | MB_ICONERROR);
        return FALSE;
    }

    // Проверяем поддержку OpenGL 3.3
    if (!GLEW_VERSION_3_3) {
        MessageBoxA(NULL, "OpenGL 3.3 is not supported", "Error", MB_OK | MB_ICONERROR);
        return FALSE;
    }

    glShadeModel(GL_SMOOTH);
    glClearColor(0.2f, 0.3f, 0.5f, 0.5f);
    glClearDepth(1.0f);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);
    glEnable(GL_NORMALIZE);

    // Создаём шейдерную программу
    if (!CreateShaderProgram()) {
        MessageBoxA(NULL, "Failed to create shader program", "Error", MB_OK | MB_ICONERROR);
        return FALSE;
    }

    // Создаём геометрию куба
    CreateCubeGeometry();

    // Загрузка текстур
    if (!LoadBMPTexture("1.bmp", &tableTexture)) {
        MessageBoxA(NULL, "Failed to load texture '1.bmp'", "Error", MB_OK | MB_ICONERROR);
    }
    if (!LoadBMPTexture("fool.bmp", &floorTexture)) {
        MessageBoxA(NULL, "Failed to load texture 'fool.bmp' (floor)", "Error", MB_OK | MB_ICONERROR);
    }
    if (!LoadBMPTexture("pat.bmp", &mousepadTexture)) {
        MessageBoxA(NULL, "Failed to load texture 'pat.bmp' (mousepad)", "Error", MB_OK | MB_ICONERROR);
    }

    // Загрузка моделей
    if (LoadMouseOBJ("mouse.obj")) {
        CreateMouseDisplayList();
    }
    else {
        printf("Failed to load mouse model!\n");
    }

    if (LoadOBJModel("OldMonitor03.obj")) {
        CreateMonitorDisplayList();
        monitorLoaded = true;
    }
    else {
        printf("Failed to load monitor model!\n");
    }

    return TRUE;
}
// ========== ЗАГРУЗКА ТЕКСТУР BMP (С MIPMAPS) ==========
BOOL LoadBMPTexture(const char* filename, GLuint* textureID) {
    FILE* file = fopen(filename, "rb");
    if (!file) return FALSE;

    BITMAPFILEHEADER bmfh;
    fread(&bmfh, sizeof(BITMAPFILEHEADER), 1, file);
    BITMAPINFOHEADER bmih;
    fread(&bmih, sizeof(BITMAPINFOHEADER), 1, file);

    if (bmih.biBitCount != 24) {
        fclose(file);
        return FALSE;
    }

    int width = bmih.biWidth;
    int height = bmih.biHeight;
    int rowSize = ((width * 3 + 3) / 4) * 4;
    unsigned char* data = new unsigned char[rowSize * height];

    fseek(file, bmfh.bfOffBits, SEEK_SET);
    fread(data, rowSize, height, file);
    fclose(file);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int index = y * rowSize + x * 3;
            unsigned char temp = data[index];
            data[index] = data[index + 2];
            data[index + 2] = temp;
        }
    }

    glGenTextures(1, textureID);
    glBindTexture(GL_TEXTURE_2D, *textureID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);

    delete[] data;
    return TRUE;
}
bool LoadMouseOBJ(const char* filename) {
    FILE* file = fopen(filename, "r");
    if (!file) {
        char errorMsg[256];
        sprintf(errorMsg, "Cannot open mouse model: %s", filename);
        MessageBoxA(NULL, errorMsg, "Error", MB_OK | MB_ICONERROR);
        return false;
    }

    // Очищаем старые данные
    mouseVertices.clear();
    mouseNormals.clear();
    mouseTexCoords.clear();
    mouseFaces.clear();

    std::vector<std::string> lines;
    char buffer[1024];
    while (fgets(buffer, sizeof(buffer), file)) {
        size_t len = strlen(buffer);
        if (len > 0 && buffer[len - 1] == '\n') buffer[len - 1] = '\0';
        if (len > 0 && buffer[len - 1] == '\r') buffer[len - 1] = '\0';
        if (strlen(buffer) > 1) lines.emplace_back(buffer);
    }
    fclose(file);

    // Этап 1: читаем v, vt, vn
    for (const auto& line : lines) {
        if (line[0] == 'v') {
            if (line.size() > 1 && line[1] == ' ') {
                OBJVertex v;
                if (sscanf(line.c_str() + 2, "%f %f %f", &v.x, &v.y, &v.z) == 3)
                    mouseVertices.push_back(v);
            }
            else if (line.size() > 2 && line[1] == 't') {
                OBJTexCoord vt;
                if (sscanf(line.c_str() + 3, "%f %f", &vt.u, &vt.v) == 2)
                    mouseTexCoords.push_back(vt);
            }
            else if (line.size() > 2 && line[1] == 'n') {
                OBJNormal vn;
                if (sscanf(line.c_str() + 3, "%f %f %f", &vn.x, &vn.y, &vn.z) == 3)
                    mouseNormals.push_back(vn);
            }
        }
    }

    // Этап 2: читаем f и триангулируем
    for (const auto& line : lines) {
        if (line.empty() || line[0] != 'f') continue;
        std::istringstream iss(line.substr(1));
        std::vector<std::array<int, 3>> face;
        std::string token;

        while (iss >> token) {
            if (token.empty()) continue;
            std::array<int, 3> idx = { 0, 0, 0 };
            size_t pos1 = token.find('/');

            if (pos1 == std::string::npos) {
                // Только вершины: "v"
                idx[0] = std::stoi(token);
            }
            else {
                // Есть хотя бы один слеш
                idx[0] = std::stoi(token.substr(0, pos1));
                size_t pos2 = token.find('/', pos1 + 1);

                if (pos2 == std::string::npos) {
                    // Формат "v/vt"
                    if (pos1 + 1 < token.size())
                        idx[1] = std::stoi(token.substr(pos1 + 1));
                }
                else {
                    // Формат "v/vt/vn"
                    if (pos1 + 1 < pos2)
                        idx[1] = std::stoi(token.substr(pos1 + 1, pos2 - pos1 - 1));
                    if (pos2 + 1 < token.size())
                        idx[2] = std::stoi(token.substr(pos2 + 1));
                }
            }
            face.push_back(idx);
        }

        if (face.size() < 3) continue;

        // Триангуляция веером от первой вершины
        for (size_t i = 2; i < face.size(); ++i) {
            OBJFace tri;
            tri.v[0] = face[0][0];
            tri.vt[0] = face[0][1];
            tri.vn[0] = face[0][2];

            tri.v[1] = face[i - 1][0];
            tri.vt[1] = face[i - 1][1];
            tri.vn[1] = face[i - 1][2];

            tri.v[2] = face[i][0];
            tri.vt[2] = face[i][1];
            tri.vn[2] = face[i][2];

            mouseFaces.push_back(tri);
        }
    }

    // Отладочная информация
    printf("=== Mouse OBJ Load Report ===\n");
    printf("File: %s\n", filename);
    printf("Vertices: %zu\n", mouseVertices.size());
    printf("Normals: %zu\n", mouseNormals.size());
    printf("TexCoords: %zu\n", mouseTexCoords.size());
    printf("Triangles: %zu\n", mouseFaces.size());
    printf("==============================\n");

    // Проверяем наличие нормалей
    if (mouseNormals.empty()) {
        printf("WARNING: Mouse model has no normals! Lighting may not work correctly.\n");
        printf("Consider recalculating normals or using a different model.\n");
    }

    return !mouseVertices.empty() && !mouseFaces.empty();
}

void CreateMouseDisplayList() {
    if (mouseDisplayList != 0) {
        glDeleteLists(mouseDisplayList, 1);
    }
    mouseDisplayList = glGenLists(1);
    glNewList(mouseDisplayList, GL_COMPILE);

    // Включаем освещение
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);

    GLfloat matAmbient[] = { 0.4f, 0.4f, 0.0f, 1.0f };
    GLfloat matDiffuse[] = { 0.6f, 0.6f, 0.0f, 1.0f };
    GLfloat matSpecular[] = { 0.7f, 0.7f, 0.0f, 1.0f };
    GLfloat matShininess = 7.0f;

    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, matAmbient);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, matDiffuse);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, matSpecular);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, matShininess);
    glColor3f(0.4f, 0.4, 0.1f);
    for (size_t i = 0; i < mouseFaces.size(); i++) {
        const OBJFace& face = mouseFaces[i];
        if (face.v[0] > 0 && face.v[1] > 0 && face.v[2] > 0) {
            glBegin(GL_TRIANGLES);
            for (int j = 0; j < 3; j++) {
                int vi = face.v[j] - 1;
                int vni = face.vn[j] - 1;
                int vti = face.vt[j] - 1;
                if (vni >= 0 && vni < (int)mouseNormals.size()) {
                    glNormal3f(mouseNormals[vni].x, mouseNormals[vni].y, mouseNormals[vni].z);
                }
                else {
                    // Если нормали нет, вычисляем её из вершин
                    if (j == 0) {
                        // Вычисляем нормаль для треугольника
                        if (vi >= 0 && vi + 2 < (int)mouseVertices.size()) {
                            OBJVertex v1 = mouseVertices[face.v[0] - 1];
                            OBJVertex v2 = mouseVertices[face.v[1] - 1];
                            OBJVertex v3 = mouseVertices[face.v[2] - 1];

                            // Вычисляем векторы
                            float v1x = v2.x - v1.x;
                            float v1y = v2.y - v1.y;
                            float v1z = v2.z - v1.z;

                            float v2x = v3.x - v1.x;
                            float v2y = v3.y - v1.y;
                            float v2z = v3.z - v1.z;

                            // Векторное произведение
                            float nx = v1y * v2z - v1z * v2y;
                            float ny = v1z * v2x - v1x * v2z;
                            float nz = v1x * v2y - v1y * v2x;

                            // Нормализуем
                            float length = sqrt(nx * nx + ny * ny + nz * nz);
                            if (length > 0.0001f) {
                                nx /= length;
                                ny /= length;
                                nz /= length;
                            }

                            glNormal3f(nx, ny, nz);
                        }
                    }
                }

                // Устанавливаем текстурные координаты
                if (vti >= 0 && vti < (int)mouseTexCoords.size()) {
                    glTexCoord2f(mouseTexCoords[vti].u, mouseTexCoords[vti].v);
                }

                // Устанавливаем вершину
                if (vi >= 0 && vi < (int)mouseVertices.size()) {
                    glVertex3f(mouseVertices[vi].x, mouseVertices[vi].y, mouseVertices[vi].z);
                }
            }
            glEnd();
        }
    }

    glEndList();
    mouseLoaded = true;
    printf("Mouse display list created successfully\n");
}

void DrawMouse() {
    glPushMatrix();

    // Позиция мыши на коврике
    glTranslatef(-300.0f, -215.0f, -100.0f);
    glScalef(10.0f, 10.0f, 10.0f);
    glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 0.2f);
    // Рисуем мышь
    if (mouseDisplayList != 0) {
        glCallList(mouseDisplayList);
    }
    glPopMatrix();
}

void DrawMousepad() {
    // Материал для коврика
    GLfloat pad_ambient[] = { 0.2f, 0.2f, 0.2f, 1.0f };
    GLfloat pad_diffuse[] = { 0.8f, 0.8f, 0.8f, 1.0f };
    GLfloat pad_specular[] = { 0.6f, 0.6f, 0.6f, 1.0f };

    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, pad_ambient);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, pad_diffuse);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, pad_specular);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 0.2f);

    glPushMatrix();
    glTranslatef(-300.0f, -220.0f, -100.0f);

    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, mousepadTexture);
    glColor3f(1.0f, 1.0f, 1.0f);

    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);

    glTexCoord2f(0.0f, 0.0f); glVertex3f(-50.0f, 0.0f, -40.0f);
    glTexCoord2f(1.0f, 0.0f); glVertex3f(50.0f, 0.0f, -40.0f);
    glTexCoord2f(1.0f, 1.0f); glVertex3f(50.0f, 0.0f, 40.0f);
    glTexCoord2f(0.0f, 1.0f); glVertex3f(-50.0f, 0.0f, 40.0f);
    glEnd();

    glDisable(GL_TEXTURE_2D);
    glPopMatrix();
}

// ========== ФУНКЦИИ ДЛЯ МОНИТОРА ==========

bool LoadOBJModel(const char* filename) {
    FILE* file = fopen(filename, "r");
    if (!file) {
        char errorMsg[256];
        sprintf(errorMsg, "Cannot open file: %s", filename);
        MessageBoxA(NULL, errorMsg, "Error", MB_OK | MB_ICONERROR);
        return false;
    }

    monitorVertices.clear();
    monitorNormals.clear();
    monitorTexCoords.clear();
    monitorFaces.clear();

    std::vector<std::string> lines;
    char buffer[1024];
    while (fgets(buffer, sizeof(buffer), file)) {
        // Убираем \n
        size_t len = strlen(buffer);
        if (len > 0 && buffer[len - 1] == '\n') buffer[len - 1] = '\0';
        if (len > 0 && buffer[len - 1] == '\r') buffer[len - 1] = '\0';
        if (strlen(buffer) > 1) lines.emplace_back(buffer);
    }
    fclose(file);

    // Этап 1: читаем v, vt, vn
    for (const auto& line : lines) {
        if (line[0] == 'v') {
            if (line.size() > 1 && line[1] == ' ') {
                OBJVertex v;
                if (sscanf(line.c_str() + 2, "%f %f %f", &v.x, &v.y, &v.z) == 3)
                    monitorVertices.push_back(v);
            }
            else if (line.size() > 2 && line[1] == 't') {
                OBJTexCoord vt;
                if (sscanf(line.c_str() + 3, "%f %f", &vt.u, &vt.v) == 2)
                    monitorTexCoords.push_back(vt);
            }
            else if (line.size() > 2 && line[1] == 'n') {
                OBJNormal vn;
                if (sscanf(line.c_str() + 3, "%f %f %f", &vn.x, &vn.y, &vn.z) == 3)
                    monitorNormals.push_back(vn);
            }
        }
    }

    // Этап 2: читаем f и триангулируем
    for (const auto& line : lines) {
        if (line.empty() || line[0] != 'f') continue;

        std::istringstream iss(line.substr(1));
        std::vector<std::array<int, 3>> face; // {v, vt, vn}

        std::string token;
        while (iss >> token) {
            if (token.empty()) continue;
            std::array<int, 3> idx = { 0, 0, 0 };

            size_t pos1 = token.find('/');
            if (pos1 == std::string::npos) {
                idx[0] = std::stoi(token);
            }
            else {
                idx[0] = std::stoi(token.substr(0, pos1));
                size_t pos2 = token.find('/', pos1 + 1);
                if (pos2 == std::string::npos) {
                    if (pos1 + 1 < token.size())
                        idx[1] = std::stoi(token.substr(pos1 + 1));
                }
                else {
                    idx[1] = std::stoi(token.substr(pos1 + 1, pos2 - pos1 - 1));
                    idx[2] = std::stoi(token.substr(pos2 + 1));
                }
            }
            face.push_back(idx);
        }

        // Триангуляция: fan из первой вершины
        if (face.size() < 3) continue;

        for (size_t i = 2; i < face.size(); ++i) {
            OBJFace tri;
            // Первая вершина
            tri.v[0] = face[0][0]; tri.vt[0] = face[0][1]; tri.vn[0] = face[0][2];
            // Вторая
            tri.v[1] = face[i - 1][0]; tri.vt[1] = face[i - 1][1]; tri.vn[1] = face[i - 1][2];
            // Третья
            tri.v[2] = face[i][0]; tri.vt[2] = face[i][1]; tri.vn[2] = face[i][2];
            monitorFaces.push_back(tri);
        }
    }

    printf("=== OBJ Model Load Report ===\n");
    printf("File: %s\n", filename);
    printf("Vertices: %zu\n", monitorVertices.size());
    printf("Normals: %zu\n", monitorNormals.size());
    printf("TexCoords: %zu\n", monitorTexCoords.size());
    printf("Triangles after triangulation: %zu\n", monitorFaces.size());
    printf("==============================\n");

    return !monitorVertices.empty() && !monitorFaces.empty();
}

void CreateMonitorDisplayList() {
    if (monitorDisplayList != 0) {
        glDeleteLists(monitorDisplayList, 1);
    }

    monitorDisplayList = glGenLists(1);
    glNewList(monitorDisplayList, GL_COMPILE);

    // Включаем освещение для модели
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);

    // Устанавливаем материал для всего монитора
    GLfloat matAmbient[] = { 0.3f, 0.3f, 0.3f, 1.0f };
    GLfloat matDiffuse[] = { 0.7f, 0.7f, 0.7f, 1.0f };
    GLfloat matSpecular[] = { 0.9f, 0.9f, 0.9f, 1.0f };
    GLfloat matShininess = 60.0f;

    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, matAmbient);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, matDiffuse);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, matSpecular);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, matShininess);

    glColor3f(0.3f, 0.3f, 0.3f); // Серый цвет

    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glEnable(GL_POLYGON_SMOOTH);
    glHint(GL_POLYGON_SMOOTH_HINT, GL_NICEST);
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);

    // Рисуем все грани из OBJ
    for (size_t i = 0; i < monitorFaces.size(); i++) {
        const OBJFace& face = monitorFaces[i];

        if (face.v[0] > 0 && face.v[1] > 0 && face.v[2] > 0) {
            glBegin(GL_TRIANGLES);

            for (int j = 0; j < 3; j++) {
                int vi = face.v[j] - 1;
                int vni = face.vn[j] - 1;
                int vti = face.vt[j] - 1;

                if (vni >= 0 && vni < (int)monitorNormals.size()) {
                    glNormal3f(monitorNormals[vni].x,
                        monitorNormals[vni].y,
                        monitorNormals[vni].z);
                }

                if (vti >= 0 && vti < (int)monitorTexCoords.size()) {
                    glTexCoord2f(monitorTexCoords[vti].u,
                        monitorTexCoords[vti].v);
                }

                if (vi >= 0 && vi < (int)monitorVertices.size()) {
                    glVertex3f(monitorVertices[vi].x,
                        monitorVertices[vi].y,
                        monitorVertices[vi].z);
                }
            }

            glEnd();
        }
    }

    glDisable(GL_POLYGON_SMOOTH);
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_FALSE);

    glEndList();

    monitorLoaded = true;
    printf("Monitor display list created successfully\n");
    printf("Model has %zu vertices and %zu faces\n",
        monitorVertices.size(), monitorFaces.size());
}

void DrawMonitor() {
    if (!monitorLoaded) {
        if (LoadOBJModel("OldMonitor03.obj")) {
            CreateMonitorDisplayList();
            monitorLoaded = true;
        }
        else {
            printf("Failed to load monitor model!\n");
            return;
        }
    }

    glPushMatrix();
    glTranslatef(100.0f, -70.0f, 150.0f);
    glScalef(100.0f, 100.0f, 100.0f);
    glRotatef(180.0f, 0.0f, 1.0f, 0.0f);

    if (monitorDisplayList != 0) {
        glCallList(monitorDisplayList);

        glPushMatrix();
        glTranslatef(0.0f, 0.25f, -0.84f);
        DrawMonitorScreen();
        glPopMatrix();
    }

    glPopMatrix();
}

// ========== ОСНОВНАЯ ФУНКЦИЯ РЕНДЕРИНГА ==========



// ========== СИСТЕМНЫЕ ФУНКЦИИ ==========

GLvoid ReSizeGLScene(GLsizei width, GLsizei height) {
    if (height == 0) height = 1;
    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0f, (GLfloat)width / (GLfloat)height, 0.1f, 10000.0f);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

void KillGLWindow() {
    // Освобождаем шейдерные ресурсы
    if (shaderProgram != 0) {
        glDeleteProgram(shaderProgram);
        shaderProgram = 0;
    }

    if (cubeVAO != 0) {
        glDeleteVertexArrays(1, &cubeVAO);
        cubeVAO = 0;
    }

    if (cubeVBO != 0) {
        glDeleteBuffers(1, &cubeVBO);
        cubeVBO = 0;
    }

    if (cubeEBO != 0) {
        glDeleteBuffers(1, &cubeEBO);
        cubeEBO = 0;
    }

    // Освобождаем текстуры
    if (floorTexture != 0) {
        glDeleteTextures(1, &floorTexture);
        floorTexture = 0;
    }

    if (tableTexture != 0) {
        glDeleteTextures(1, &tableTexture);
        tableTexture = 0;
    }

    if (mousepadTexture != 0) {
        glDeleteTextures(1, &mousepadTexture);
        mousepadTexture = 0;
    }

    // Освобождаем дисплейные списки
    if (monitorDisplayList != 0) {
        glDeleteLists(monitorDisplayList, 1);
        monitorDisplayList = 0;
    }

    if (mouseDisplayList != 0) {
        glDeleteLists(mouseDisplayList, 1);
        mouseDisplayList = 0;
    }

    // Оригинальный код KillGLWindow
    if (hRC) {
        if (!wglMakeCurrent(NULL, NULL))
            MessageBoxA(NULL, "Release Of DC And RC Failed.", "SHUTDOWN ERROR", MB_OK | MB_ICONINFORMATION);
        if (!wglDeleteContext(hRC))
            MessageBoxA(NULL, "Release Rendering Context Failed.", "SHUTDOWN ERROR", MB_OK | MB_ICONINFORMATION);
        hRC = NULL;
    }

    if (hDC && !ReleaseDC(hWnd, hDC)) {
        MessageBoxA(NULL, "Release Device Context Failed.", "SHUTDOWN ERROR", MB_OK | MB_ICONINFORMATION);
        hDC = NULL;
    }

    if (hWnd && !DestroyWindow(hWnd)) {
        MessageBoxA(NULL, "Could Not Release hWnd.", "SHUTDOWN ERROR", MB_OK | MB_ICONINFORMATION);
        hWnd = NULL;
    }

    if (!UnregisterClassA("OpenGL", hInstance)) {
        MessageBoxA(NULL, "Could Not Unregister Class.", "SHUTDOWN ERROR", MB_OK | MB_ICONINFORMATION);
        hInstance = NULL;
    }
}

BOOL CreateGLWindow(const char* title, int width, int height, int bits, bool fullscreenflag) {
    GLuint PixelFormat;
    WNDCLASSA wc;
    DWORD dwExStyle;
    DWORD dwStyle;
    RECT WindowRect;
    WindowRect.left = (long)0;
    WindowRect.right = (long)width;
    WindowRect.top = (long)0;
    WindowRect.bottom = (long)height;
    hInstance = GetModuleHandle(NULL);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = (WNDPROC)WndProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIcon(NULL, IDI_WINLOGO);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "OpenGL";
    if (!RegisterClassA(&wc)) {
        MessageBoxA(NULL, "Failed To Register The Window Class.", "ERROR", MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    if (fullscreenflag) {
        DEVMODE dmScreenSettings;
        memset(&dmScreenSettings, 0, sizeof(dmScreenSettings));
        dmScreenSettings.dmSize = sizeof(dmScreenSettings);
        dmScreenSettings.dmPelsWidth = width;
        dmScreenSettings.dmPelsHeight = height;
        dmScreenSettings.dmBitsPerPel = bits;
        dmScreenSettings.dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT;
        if (ChangeDisplaySettings(&dmScreenSettings, CDS_FULLSCREEN) != DISP_CHANGE_SUCCESSFUL) {
            MessageBoxA(NULL, "Fullscreen Mode Not Supported.", "ERROR", MB_OK | MB_ICONEXCLAMATION);
            fullscreenflag = FALSE;
        }
    }
    if (fullscreenflag) {
        dwExStyle = WS_EX_APPWINDOW;
        dwStyle = WS_POPUP;
        ShowCursor(FALSE);
    }
    else {
        dwExStyle = WS_EX_APPWINDOW | WS_EX_WINDOWEDGE;
        dwStyle = WS_OVERLAPPEDWINDOW;
    }
    AdjustWindowRectEx(&WindowRect, dwStyle, FALSE, dwExStyle);
    if (!(hWnd = CreateWindowExA(dwExStyle, "OpenGL", title, dwStyle | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
        0, 0, WindowRect.right - WindowRect.left, WindowRect.bottom - WindowRect.top, NULL, NULL, hInstance, NULL))) {
        KillGLWindow();
        MessageBoxA(NULL, "Window Creation Error.", "ERROR", MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }

    // Обновлённый PIXELFORMATDESCRIPTOR для поддержки шейдеров
    static PIXELFORMATDESCRIPTOR pfd = {
        sizeof(PIXELFORMATDESCRIPTOR),
        1,
        PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
        PFD_TYPE_RGBA,
        24,
        0, 0, 0, 0, 0, 0,
        0,
        0,
        0,
        0, 0, 0, 0,
        24, // 24-битный буфер глубины
        0,
        0,
        PFD_MAIN_PLANE,
        0,
        0, 0, 0
    };

    if (!(hDC = GetDC(hWnd))) {
        KillGLWindow();
        MessageBoxA(NULL, "Can't Create A GL Device Context.", "ERROR", MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    if (!(PixelFormat = ChoosePixelFormat(hDC, &pfd))) {
        KillGLWindow();
        MessageBoxA(NULL, "Can't Find A Suitable PixelFormat.", "ERROR", MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    if (!SetPixelFormat(hDC, PixelFormat, &pfd)) {
        KillGLWindow();
        MessageBoxA(NULL, "Can't Set The PixelFormat.", "ERROR", MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    if (!(hRC = wglCreateContext(hDC))) {
        KillGLWindow();
        MessageBoxA(NULL, "Can't Create A GL Rendering Context.", "ERROR", MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    if (!wglMakeCurrent(hDC, hRC)) {
        KillGLWindow();
        MessageBoxA(NULL, "Can't Activate The GL Rendering Context.", "ERROR", MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    ShowWindow(hWnd, SW_SHOW);
    SetForegroundWindow(hWnd);
    SetFocus(hWnd);
    ReSizeGLScene(width, height);
    if (!InitGL()) {
        KillGLWindow();
        MessageBoxA(NULL, "Initialization Failed.", "ERROR", MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    return TRUE;
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_ACTIVATE:
        if (!HIWORD(wParam)) active = TRUE;
        else active = FALSE;
        return 0;

    case WM_SYSCOMMAND:
        switch (wParam) {
        case SC_SCREENSAVE:
        case SC_MONITORPOWER:
            return 0;
        }
        break;

    case WM_CLOSE:
        PostQuitMessage(0);
        return 0;

    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    {
        keys[wParam] = TRUE;

        BOOL isExtended = (lParam & 0x01000000) != 0;
        int scanCode = (lParam >> 16) & 0xFF;

        // Буквы A-Z
        if (wParam >= 'A' && wParam <= 'Z') {
            keyStates[wParam] = TRUE;
        }
        // Цифры 0-9
        else if (wParam >= '0' && wParam <= '9') {
            keyStates[wParam] = TRUE;
        }
        // Символы
        else if (wParam == 0xDC) {
            keyStates['\\'] = TRUE;
        }
        else if (wParam == 0xDE) {
            keyStates['\''] = TRUE;
            keyStates[VK_RIGHT] = FALSE;
        }
        else if (wParam == 0xBA) {
            keyStates[';'] = TRUE;
        }
        else if (wParam == 0xBC) {
            keyStates[','] = TRUE;
        }
        else if (wParam == 0xBE) {
            keyStates['.'] = TRUE;
        }
        else if (wParam == 0xBD) {
            keyStates['-'] = TRUE;
        }
        else if (wParam == 0xBB) {
            keyStates['='] = TRUE;
        }
        else if (wParam == 0xDB) {
            keyStates['['] = TRUE;
            keyStates[VK_LWIN] = FALSE;
            keyStates[VK_RWIN] = FALSE;
        }
        else if (wParam == 0xDD) {
            keyStates[']'] = TRUE;
        }
        else if (wParam == 0xC0) {
            keyStates['`'] = TRUE;
        }
        else if (wParam == 0xBF) {
            keyStates['/'] = TRUE;
        }
        // Пробел
        else if (wParam == VK_SPACE) {
            keyStates[VK_SPACE] = TRUE;
        }
        // Tab
        else if (wParam == VK_TAB) {
            keyStates[VK_TAB] = TRUE;
        }
        // Enter
        else if (wParam == VK_RETURN) {
            keyStates[VK_RETURN] = TRUE;
        }
        // Shift - определяем по скан-коду
        else if (wParam == VK_SHIFT) {
            if (scanCode == 0x36) {
                keyStates[VK_RSHIFT] = TRUE;
                keyStates[VK_LSHIFT] = FALSE;
            }
            else {
                keyStates[VK_LSHIFT] = TRUE;
                keyStates[VK_RSHIFT] = FALSE;
            }
        }
        // Control
        else if (wParam == VK_CONTROL) {
            if (isExtended) {
                keyStates[VK_RCONTROL] = TRUE;
                keyStates[VK_LCONTROL] = FALSE;
            }
            else {
                keyStates[VK_LCONTROL] = TRUE;
                keyStates[VK_RCONTROL] = FALSE;
            }
        }
        // Alt
        else if (wParam == VK_MENU) {
            if (isExtended) {
                keyStates[VK_RMENU] = TRUE;
                keyStates[VK_LMENU] = FALSE;
                keyStates[VK_LCONTROL] = TRUE;
            }
            else {
                keyStates[VK_LMENU] = TRUE;
                keyStates[VK_RMENU] = FALSE;
            }
        }
        // Delete
        else if (wParam == VK_DELETE) {
            keyStates[VK_DELETE] = TRUE;
        }
        // Caps Lock
        else if (wParam == VK_CAPITAL) {
            keyStates[VK_CAPITAL] = TRUE;
        }
        // Backspace
        else if (wParam == VK_BACK) {
            keyStates[VK_BACK] = TRUE;
        }
        // F1
        else if (wParam == VK_F1) {
            keyStates[VK_F1] = TRUE;
        }
        // Стрелка вправо
        else if (wParam == VK_RIGHT) {
            keyStates[VK_RIGHT] = TRUE;
            keyStates['\''] = FALSE;
        }
        // Остальные стрелки
        else if (wParam == VK_LEFT) {
            keyStates[VK_LEFT] = TRUE;
        }
        else if (wParam == VK_UP) {
            keyStates[VK_UP] = TRUE;
        }
        else if (wParam == VK_DOWN) {
            keyStates[VK_DOWN] = TRUE;
        }
        // Windows клавиши - игнорируем
        else if (wParam == VK_LWIN || wParam == VK_RWIN) {
            // Ничего не делаем
        }

        return 0;
    }

    case WM_KEYUP:
    case WM_SYSKEYUP:
    {
        keys[wParam] = FALSE;

        BOOL isExtendedUp = (lParam & 0x01000000) != 0;
        int scanCode = (lParam >> 16) & 0xFF;

        // Буквы A-Z
        if (wParam >= 'A' && wParam <= 'Z') {
            keyStates[wParam] = FALSE;
        }
        // Цифры 0-9
        else if (wParam >= '0' && wParam <= '9') {
            keyStates[wParam] = FALSE;
        }
        // Символы
        else if (wParam == 0xDC) {
            keyStates['\\'] = FALSE;
        }
        else if (wParam == 0xDE) {
            keyStates['\''] = FALSE;
        }
        else if (wParam == 0xBA) {
            keyStates[';'] = FALSE;
        }
        else if (wParam == 0xBC) {
            keyStates[','] = FALSE;
        }
        else if (wParam == 0xBE) {
            keyStates['.'] = FALSE;
        }
        else if (wParam == 0xBD) {
            keyStates['-'] = FALSE;
        }
        else if (wParam == 0xBB) {
            keyStates['='] = FALSE;
        }
        else if (wParam == 0xDB) {
            keyStates['['] = FALSE;
        }
        else if (wParam == 0xDD) {
            keyStates[']'] = FALSE;
        }
        else if (wParam == 0xC0) {
            keyStates['`'] = FALSE;
        }
        else if (wParam == 0xBF) {
            keyStates['/'] = FALSE;
        }
        // Пробел
        else if (wParam == VK_SPACE) {
            keyStates[VK_SPACE] = FALSE;
        }
        // Tab
        else if (wParam == VK_TAB) {
            keyStates[VK_TAB] = FALSE;
        }
        // Enter
        else if (wParam == VK_RETURN) {
            keyStates[VK_RETURN] = FALSE;
        }
        // Shift
        else if (wParam == VK_SHIFT) {
            if (scanCode == 0x36) {
                keyStates[VK_RSHIFT] = FALSE;
            }
            else {
                keyStates[VK_LSHIFT] = FALSE;
            }
        }
        // Control
        else if (wParam == VK_CONTROL) {
            if (isExtendedUp) {
                keyStates[VK_RCONTROL] = FALSE;
            }
            else {
                keyStates[VK_LCONTROL] = FALSE;
            }
            if (!keys[VK_CONTROL]) {
                keyStates[VK_LCONTROL] = FALSE;
                keyStates[VK_RCONTROL] = FALSE;
            }
        }
        // Alt
        else if (wParam == VK_MENU) {
            if (isExtendedUp) {
                keyStates[VK_RMENU] = FALSE;
                keyStates[VK_LCONTROL] = FALSE;
            }
            else {
                keyStates[VK_LMENU] = FALSE;
            }
            if (!keys[VK_MENU]) {
                keyStates[VK_LMENU] = FALSE;
                keyStates[VK_RMENU] = FALSE;
            }
        }
        // Delete
        else if (wParam == VK_DELETE) {
            keyStates[VK_DELETE] = FALSE;
        }
        // Caps Lock
        else if (wParam == VK_CAPITAL) {
            keyStates[VK_CAPITAL] = FALSE;
        }
        // Backspace
        else if (wParam == VK_BACK) {
            keyStates[VK_BACK] = FALSE;
        }
        // F1
        else if (wParam == VK_F1) {
            keyStates[VK_F1] = FALSE;
        }
        // Стрелка вправо
        else if (wParam == VK_RIGHT) {
            keyStates[VK_RIGHT] = FALSE;
        }
        // Остальные стрелки
        else if (wParam == VK_LEFT) {
            keyStates[VK_LEFT] = FALSE;
        }
        else if (wParam == VK_UP) {
            keyStates[VK_UP] = FALSE;
        }
        else if (wParam == VK_DOWN) {
            keyStates[VK_DOWN] = FALSE;
        }
        // Windows клавиши
        else if (wParam == VK_LWIN || wParam == VK_RWIN) {
            // Ничего не делаем
        }

        return 0;
    }

    case WM_SIZE:
        ReSizeGLScene(LOWORD(lParam), HIWORD(lParam));
        return 0;
    }
    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
}

int APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    MSG msg;
    BOOL done = FALSE;

    if (!CreateGLWindow("3D Keyboard Scene with Shaders", 800, 600, 16, FALSE)) {
        return 0;
    }

    while (!done) {
        if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                done = TRUE;
            }
            else {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
        }
        else {
            if (active) {
                if (keys[VK_ESCAPE])
                    done = TRUE;
                else
                    DrawGLScene();
            }
        }
    }

    KillGLWindow();
    return (msg.wParam);
}
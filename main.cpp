#define STB_IMAGE_IMPLEMENTATION
#define NOMINMAX
#include <iostream>
#include <Windows.h>
#include <algorithm>
#include <vector>
#include <cmath>
#include "stb_image.h"
#include <GL/freeglut.h>
#include <GL/glu.h>

using namespace std;

#pragma region Variables

// Textures
unsigned int roadTex, grassTex, gameOverTex;
int width, height, nrChannels;

// Game status
bool isGameStarted = false;
bool hasWon = false;
bool isGameOver = false;

// Car
float carX = 0.0f;
float carY = -1.4f;
float carZ = 0.0f;

// Camera
bool followCamera = true;
float eyeX = 0.0f, eyeY = 5.0f, eyeZ = 15.0f;
float centerX = 0.0f, centerY = 0.0f, centerZ = -20.0f;

// Road boundaries
const float roadLeft = -3.5f;
const float roadRight = 3.5f;

// Physics
float velocityZ = 0.0f;
float velocityX = 0.0f;
const float maxSpeed = 1.8f;
const float acceleration = 0.08f;
const float friction = 0.92f;

bool isKeyUp = false, isKeyDown = false, isKeyLeft = false, isKeyRight = false;

// Obstacles
struct Obstacle {
    float x, z, radius;
};
vector<Obstacle> obstacles;

#pragma endregion

float clampf(float v, float mn, float mx) {
    return max(mn, min(mx, v));
}

unsigned int loadTexture(const char* filename) {
    unsigned int texID;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(filename, &width, &height, &nrChannels, 0);

    if (data) {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);   //needed for RGB images
        glGenTextures(1, &texID);
        glBindTexture(GL_TEXTURE_2D, texID);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        GLenum format = (nrChannels == 4) ? GL_RGBA : GL_RGB;
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);

        stbi_image_free(data);
        cout << "Successfully loaded: " << filename << endl;
        return texID;
    }
    else {
        cout << "Failed to load: " << filename << " | Reason: " << stbi_failure_reason() << endl;
        return 0;
    }
}

//Obstacles + Collision 
void initObstacles() {
    obstacles.push_back({ 0.0f, -50.0f, 1.2f });
    obstacles.push_back({ -2.0f, -150.0f, 1.2f });
    obstacles.push_back({ 2.5f, -300.0f, 1.2f });
    obstacles.push_back({ -1.5f, -450.0f, 1.2f });
    obstacles.push_back({ 1.0f, -700.0f, 1.2f });
}

// Distance-based collision: car and obstacle are treated as circles
bool checkCollision(float nextX, float nextZ) {
    float carRadius = 1.2f;
    for (auto& obs : obstacles) {
        float dx = nextX - obs.x;
        float dz = nextZ - obs.z;
        float distance = sqrt(dx * dx + dz * dz);

        if (distance < (carRadius + obs.radius)) {
            return true;
        }
    }
    return false;
}

//put everything back to the starting state
void resetGame() {
    carX = 0.0f;
    carZ = 0.0f;
    velocityX = 0.0f;
    velocityZ = 0.0f;
    isKeyUp = isKeyDown = isKeyLeft = isKeyRight = false;
    isGameOver = false;
    hasWon = false;
}

//Drawing the world
void drawTree(float x, float z) {
    glPushMatrix();
    glTranslatef(x, -2.0f, z);
    glRotatef(-90, 1, 0, 0);

    glColor3f(0.4f, 0.2f, 0.0f);
    GLUquadric* quad = gluNewQuadric();
    gluCylinder(quad, 0.3, 0.3, 1.5, 12, 12);

    glTranslatef(0, 0, 1.2f);
    glColor3f(0.0f, 0.5f, 0.0f);
    glutSolidCone(1.0, 2.5, 12, 12);

    gluDeleteQuadric(quad);
    glPopMatrix();
}

void drawCloud(float x, float y, float z) {
    glPushMatrix();
    glColor3f(1.0f, 1.0f, 1.0f);
    glTranslatef(x, y, z);
    glutSolidSphere(1.2, 16, 16);
    glTranslatef(1.0, -0.2, 0);
    glutSolidSphere(0.9, 16, 16);
    glTranslatef(-2.0, 0, 0);
    glutSolidSphere(0.9, 16, 16);
    glPopMatrix();
}

void drawCar() {
    glPushMatrix();
    glTranslatef(carX, carY, carZ);

    //Body
    glColor3f(0.85f, 0.1f, 0.1f);
    glPushMatrix();
    glScalef(1.6f, 0.5f, 3.0f);
    glutSolidCube(1.0);
    glPopMatrix();

    //Top
    glColor3f(0.7f, 0.05f, 0.05f);
    glPushMatrix();
    glTranslatef(0.0f, 0.45f, -0.2f);
    glScalef(1.1f, 0.45f, 1.4f);
    glutSolidCube(1.0);
    glPopMatrix();

    //Wheels
    glColor3f(0.05f, 0.05f, 0.05f);
    float wheelX = 0.95f;
    float wheelY = -0.35f;
    float wheelZ = 1.05f;

    for (int sx : {-1, 1}) {
        for (int sz : {-1, 1}) {
            glPushMatrix();
            glTranslatef(sx * wheelX, wheelY, sz * wheelZ);
            glRotatef(90, 0, 1, 0);
            glutSolidTorus(0.08, 0.22, 12, 18);
            glPopMatrix();
        }
    }

    glPopMatrix();
}

void drawObstacles() {
    glColor3f(0.3f, 0.3f, 0.3f);
    for (auto& obs : obstacles) {
        glPushMatrix();
        glTranslatef(obs.x, -1.0f, obs.z);
        glutSolidCube(obs.radius * 2);
        glPopMatrix();
    }
}

// ---------------- 2D screens (start / game over / win) ----------------
// NEW: draws a text line centered horizontally at height y (2D mode)
void drawCenteredText(const char* text, float y) {
    int w = glutBitmapLength(GLUT_BITMAP_HELVETICA_18, (const unsigned char*)text);
    float x = -(float)w / glutGet(GLUT_WINDOW_WIDTH);
    glRasterPos2f(x, y);
    while (*text) {
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *text++);
    }
}

void begin2D() {
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(-1, 1, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
}

void end2D() {
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

//Colored full screen background with two lines of text
void drawMessageScreen(float r, float g, float b, const char* line1, const char* line2) {
    begin2D();

    glColor3f(r, g, b);
    glBegin(GL_QUADS);
    glVertex2f(-1.0f, -1.0f);
    glVertex2f(1.0f, -1.0f);
    glVertex2f(1.0f, 1.0f);
    glVertex2f(-1.0f, 1.0f);
    glEnd();

    glColor3f(0.0f, 0.0f, 0.0f);
    drawCenteredText(line1, 0.1f);
    drawCenteredText(line2, -0.1f);

    end2D();
}

void drawStartScreen() {
    drawMessageScreen(0.5f, 0.8f, 1.0f, "3D CAR RACING", "Press SPACE / ENTER / Left Click to Start");
}

void drawWinScreen() {
    drawMessageScreen(0.6f, 0.9f, 0.6f, "YOU WIN!", "Press R / Left Click to Play Again");
}

// Game Over uses a texture image covering the screen
void drawGameOverScreen() {
    begin2D();
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, gameOverTex);
    glColor3f(1.0f, 1.0f, 1.0f);

    glBegin(GL_QUADS);
    glTexCoord2d(0, 0); glVertex2f(-1.0f, -1.0f);
    glTexCoord2d(1, 0); glVertex2f(1.0f, -1.0f);
    glTexCoord2d(1, 1); glVertex2f(1.0f, 1.0f);
    glTexCoord2d(0, 1); glVertex2f(-1.0f, 1.0f);
    glEnd();

    glDisable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);
    drawCenteredText("Press R / Left Click to Restart", -0.9f);   

    end2D();
}

//Lighting 
void setupLighting() {
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE);

    // LIGHT0: sun 
    GLfloat amb0[] = { 0.35f, 0.35f, 0.35f, 1.0f };
    GLfloat diff0[] = { 0.95f, 0.95f, 0.90f, 1.0f };
    GLfloat spec0[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    GLfloat pos0[] = { -10.0f, 25.0f, 20.0f, 0.0f };

    glLightfv(GL_LIGHT0, GL_AMBIENT, amb0);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, diff0);
    glLightfv(GL_LIGHT0, GL_SPECULAR, spec0);
    glLightfv(GL_LIGHT0, GL_POSITION, pos0);

    //LIGHT1: headlights spotlight that follows the car
    GLfloat amb1[] = { 0.05f, 0.05f, 0.05f, 1.0f };
    GLfloat diff1[] = { 1.0f, 1.0f, 0.95f, 1.0f };
    GLfloat spec1[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    GLfloat spotDir[] = { 0.0f, -0.2f, -1.0f };
    GLfloat pos1[] = { carX, 1.5f, carZ - 1.6f, 1.0f };   

    glLightfv(GL_LIGHT1, GL_AMBIENT, amb1);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, diff1);
    glLightfv(GL_LIGHT1, GL_SPECULAR, spec1);
    glLightfv(GL_LIGHT1, GL_POSITION, pos1);
    glLightfv(GL_LIGHT1, GL_SPOT_DIRECTION, spotDir);
    glLightf(GL_LIGHT1, GL_SPOT_CUTOFF, 40.0f);
    glLightf(GL_LIGHT1, GL_SPOT_EXPONENT, 15.0f);
    glLightf(GL_LIGHT1, GL_CONSTANT_ATTENUATION, 0.8f);
    glLightf(GL_LIGHT1, GL_LINEAR_ATTENUATION, 0.03f);
    glLightf(GL_LIGHT1, GL_QUADRATIC_ATTENUATION, 0.002f);
}

//Camera
void updateCamera() {
    if (followCamera) {
        // Behind the car, follows it
        eyeX = carX;
        eyeY = 4.5f;
        eyeZ = carZ + 12.0f;

        centerX = carX;
        centerY = 0.0f;
        centerZ = carZ - 20.0f;
    }
    else {
        // Higher view, centered on the road
        eyeX = 0.0f;
        eyeY = 8.0f;
        eyeZ = carZ + 18.0f;

        centerX = 0.0f;
        centerY = 0.0f;
        centerZ = carZ - 25.0f;
    }
}

void background() {
    glClearColor(0.5f, 0.8f, 1.0f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);

    setupLighting();

    roadTex = loadTexture("1.jpeg");
    grassTex = loadTexture("2.jpeg");
    gameOverTex = loadTexture("game_over.png");
}

//Display
void mydraw() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    updateCamera();
    gluLookAt(eyeX, eyeY, eyeZ, centerX, centerY, centerZ, 0, 1, 0);

    setupLighting();

    // Ground (road + grass) with textures
    glEnable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glColor3f(1.0f, 1.0f, 1.0f);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);

    glBindTexture(GL_TEXTURE_2D, roadTex);
    glBegin(GL_QUADS);
    glTexCoord2d(0, 0);    glVertex3f(-5, -2, 20);
    glTexCoord2d(1, 0);    glVertex3f(5, -2, 20);
    glTexCoord2d(1, 100);  glVertex3f(5, -2, -1000);     
    glTexCoord2d(0, 100);  glVertex3f(-5, -2, -1000);
    glEnd();

    glBindTexture(GL_TEXTURE_2D, grassTex);
    glBegin(GL_QUADS);
    glTexCoord2d(0, 0);    glVertex3f(5, -2.01f, 20);
    glTexCoord2d(10, 0);   glVertex3f(100, -2.01f, 20);
    glTexCoord2d(10, 100); glVertex3f(100, -2.01f, -1000);
    glTexCoord2d(0, 100);  glVertex3f(5, -2.01f, -1000);
    glEnd();

    glBegin(GL_QUADS);
    glTexCoord2d(0, 0);    glVertex3f(-5, -2.01f, 20);
    glTexCoord2d(10, 0);   glVertex3f(-100, -2.01f, 20);
    glTexCoord2d(10, 100); glVertex3f(-100, -2.01f, -1000);
    glTexCoord2d(0, 100);  glVertex3f(-5, -2.01f, -1000);
    glEnd();

    // Finish line 
    glDisable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glVertex3f(-5, -1.99f, -940);
    glVertex3f(5, -1.99f, -940);
    glVertex3f(5, -1.99f, -950);
    glVertex3f(-5, -1.99f, -950);
    glEnd();

    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnable(GL_LIGHTING);

    // Trees
    for (int i = 0; i > -1000; i -= 30) {
        drawTree(8, (float)i);
        drawTree(-8, (float)i);
    }

    // Clouds
    for (int i = 0; i > -1000; i -= 60) {
        drawCloud(20, 15, (float)i);
        drawCloud(-25, 18, (float)i - 30);
    }
    for (int i = 0; i > -1000; i -= 200) {
        drawCloud(0, 20, (float)i - 50);
    }

    drawObstacles();
    drawCar();

    // Screens on top of the scene
    if (!isGameStarted) {
        drawStartScreen();
    }
    else if (isGameOver) {
        drawGameOverScreen();
    }
    else if (hasWon) {
        drawWinScreen();
    }

    glutSwapBuffers();
}

void reshape(int w, int h) {
    if (h == 0) h = 1;
    float ratio = w / (float)h;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45, ratio, 1, 1100);
    glMatrixMode(GL_MODELVIEW);
}

//Animation + Physics 
void timer(int v) {

    if (!isGameStarted || isGameOver || hasWon) {
        glutPostRedisplay();
        glutTimerFunc(30, timer, 0);
        return;
    }

    velocityZ *= 0.97f;                                   // engine pushes the car forward

    if (isKeyUp) velocityZ -= acceleration;               // accelerate
    if (isKeyDown) velocityZ += acceleration * 2.0f;      // brake
    if (isKeyLeft) velocityX -= acceleration;             // steer left
    if (isKeyRight) velocityX += acceleration;            // steer right

    velocityX *= friction;                                // sideways friction

    velocityZ = clampf(velocityZ, -maxSpeed, 0.0f);       // max speed limit
    velocityX = clampf(velocityX, -maxSpeed, maxSpeed);

    float nextZ = carZ + velocityZ;
    float nextX = carX + velocityX;

    nextX = clampf(nextX, roadLeft, roadRight);           // stay on the road
    nextZ = clampf(nextZ, -995.0f, 18.0f);

    if (!checkCollision(nextX, nextZ)) {
        carZ = nextZ;
        carX = nextX;
    }
    else {
        isGameOver = true;
    }

    if (carZ <= -940.0f) {                                // reached the finish line
        hasWon = true;
        cout << "You Win!" << endl;
    }

    glutPostRedisplay();
    glutTimerFunc(30, timer, 0);
}

//Input
void specialKeyboard(int key, int x, int y) {
    if (key == GLUT_KEY_UP) isKeyUp = true;
    if (key == GLUT_KEY_DOWN) isKeyDown = true;
    if (key == GLUT_KEY_LEFT) isKeyLeft = true;
    if (key == GLUT_KEY_RIGHT) isKeyRight = true;
}

void specialKeyboardUp(int key, int x, int y) {
    if (key == GLUT_KEY_UP) isKeyUp = false;
    if (key == GLUT_KEY_DOWN) isKeyDown = false;
    if (key == GLUT_KEY_LEFT) isKeyLeft = false;
    if (key == GLUT_KEY_RIGHT) isKeyRight = false;
}

void keyboard(unsigned char key, int x, int y) {
    if (key == ' ' || key == 13) isGameStarted = true;

    if ((key == 'r' || key == 'R') && (isGameOver || hasWon)) resetGame();  

    if (key == 'w' || key == 'W') isKeyUp = true;
    if (key == 's' || key == 'S') isKeyDown = true;
    if (key == 'a' || key == 'A') isKeyLeft = true;
    if (key == 'd' || key == 'D') isKeyRight = true;
    if (key == 'c' || key == 'C') followCamera = !followCamera;
    if (key == 27) exit(0);
}

void keyboardUp(unsigned char key, int x, int y) {
    if (key == 'w' || key == 'W') isKeyUp = false;
    if (key == 's' || key == 'S') isKeyDown = false;
    if (key == 'a' || key == 'A') isKeyLeft = false;
    if (key == 'd' || key == 'D') isKeyRight = false;
}

//mouse handling
// Left click  : start the game / restart after Game Over or Win
// Right click : switch camera (follow <-> high view)
void mouse(int button, int state, int x, int y) {
    if (state != GLUT_DOWN) return;

    if (button == GLUT_LEFT_BUTTON) {
        if (!isGameStarted) isGameStarted = true;
        else if (isGameOver || hasWon) resetGame();
    }
    if (button == GLUT_RIGHT_BUTTON) {
        followCamera = !followCamera;
    }
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_RGB | GLUT_DOUBLE | GLUT_DEPTH);
    glutInitWindowSize(1280, 720);
    glutCreateWindow("3D Car Racing Environment");

    background();
    initObstacles();

    glutDisplayFunc(mydraw);
    glutReshapeFunc(reshape);
    glutTimerFunc(0, timer, 0);

    glutSpecialFunc(specialKeyboard);
    glutSpecialUpFunc(specialKeyboardUp);
    glutKeyboardFunc(keyboard);
    glutKeyboardUpFunc(keyboardUp);
    glutMouseFunc(mouse);                                  

    glutMainLoop();
    return 0;
}

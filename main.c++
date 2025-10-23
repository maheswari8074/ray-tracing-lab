#include <windows.h>
#include <gl/gl.h>
#include <cmath>
#include <vector>
#include <algorithm>
#include <limits>

// Simple 3D vector class
struct Vec3 {
    float x, y, z;

    Vec3(float x = 0, float y = 0, float z = 0) : x(x), y(y), z(z) {}

    Vec3 operator+(const Vec3& v) const { return Vec3(x + v.x, y + v.y, z + v.z); }
    Vec3 operator-(const Vec3& v) const { return Vec3(x - v.x, y - v.y, z - v.z); }
    Vec3 operator*(float t) const { return Vec3(x * t, y * t, z * t); }
    Vec3 operator/(float t) const { return Vec3(x / t, y / t, z / t); }

    float dot(const Vec3& v) const { return x * v.x + y * v.y + z * v.z; }

    float length() const { return sqrtf(x * x + y * y + z * z); }

    Vec3 normalize() const {
        float len = length();
        return (len > 0) ? (*this / len) : Vec3();
    }

    Vec3 reflect(const Vec3& n) const {
        return *this - n * (2.0f * this->dot(n));
    }

    Vec3 mix(const Vec3& v, float t) const {
        return *this * (1.0f - t) + v * t;
    }

    Vec3 clamp(float min = 0.0f, float max = 1.0f) const {
        return Vec3(
            std::min(std::max(x, min), max),
            std::min(std::max(y, min), max),
            std::min(std::max(z, min), max)
        );
    }

    // renamed from sqrt() to avoid ambiguity with <cmath>
    Vec3 sqrtVec() const {
        return Vec3(::sqrtf(x), ::sqrtf(y), ::sqrtf(z));
    }
};

// Ray structure
struct Ray {
    Vec3 origin;
    Vec3 direction;

    Ray(const Vec3& o, const Vec3& d) : origin(o), direction(d.normalize()) {}
    Vec3 at(float t) const { return origin + direction * t; }
};

// Material
struct Material {
    Vec3 albedo;
    float reflectivity;
    float roughness;

    Material(const Vec3& a = Vec3(1, 1, 1), float r = 0.0f, float rough = 1.0f)
        : albedo(a), reflectivity(r), roughness(rough) {}
};

// Hit record
struct HitRecord {
    float t;
    Vec3 point;
    Vec3 normal;
    Material material;
    bool frontFace;

    void setFaceNormal(const Ray& ray, const Vec3& outwardNormal) {
        frontFace = ray.direction.dot(outwardNormal) < 0;
        normal = frontFace ? outwardNormal : outwardNormal * -1.0f;
    }
};

// Sphere
class Sphere {
public:
    Vec3 center;
    float radius;
    Material material;

    Sphere(const Vec3& c, float r, const Material& m)
        : center(c), radius(r), material(m) {}

    bool hit(const Ray& ray, float tMin, float tMax, HitRecord& rec) const {
        Vec3 oc = ray.origin - center;
        float a = ray.direction.dot(ray.direction);
        float halfB = oc.dot(ray.direction);
        float c = oc.dot(oc) - radius * radius;
        float discriminant = halfB * halfB - a * c;

        if (discriminant < 0) return false;
        float sqrtd = sqrtf(discriminant);

        float root = (-halfB - sqrtd) / a;
        if (root < tMin || root > tMax) {
            root = (-halfB + sqrtd) / a;
            if (root < tMin || root > tMax)
                return false;
        }

        rec.t = root;
        rec.point = ray.at(rec.t);
        Vec3 outwardNormal = (rec.point - center) / radius;
        rec.setFaceNormal(ray, outwardNormal);
        rec.material = material;
        return true;
    }
};

// Scene
class Scene {
public:
    std::vector<Sphere> spheres;

    void addSphere(const Sphere& sphere) {
        spheres.push_back(sphere);
    }

    bool hit(const Ray& ray, float tMin, float tMax, HitRecord& rec) const {
        HitRecord tempRec;
        bool hitAnything = false;
        float closestSoFar = tMax;

        for (const auto& s : spheres) {
            if (s.hit(ray, tMin, closestSoFar, tempRec)) {
                hitAnything = true;
                closestSoFar = tempRec.t;
                rec = tempRec;
            }
        }
        return hitAnything;
    }
};

// Ray Tracer
class RayTracer {
private:
    int width, height;
    std::vector<unsigned char> imageData;
    Scene scene;
    Vec3 cameraPos;
    Vec3 lightPos;
    int maxDepth;

    Vec3 rayColor(const Ray& ray, int depth) {
        if (depth <= 0) return Vec3(0, 0, 0);

        HitRecord rec;
        if (scene.hit(ray, 0.001f, std::numeric_limits<float>::max(), rec)) {
            Vec3 lightDir = (lightPos - rec.point).normalize();
            float diff = std::max(rec.normal.dot(lightDir), 0.0f);

            // Shadow ray
            Ray shadowRay(rec.point + rec.normal * 0.001f, lightDir);
            HitRecord shadowRec;
            float shadowDist = (lightPos - rec.point).length();
            bool inShadow = scene.hit(shadowRay, 0.001f, shadowDist, shadowRec);

            Vec3 diffuse = rec.material.albedo * diff * (inShadow ? 0.2f : 1.0f);
            Vec3 ambient = rec.material.albedo * 0.1f;

            // Reflection
            Vec3 reflected(0, 0, 0);
            if (rec.material.reflectivity > 0.0f) {
                Vec3 reflectDir = ray.direction.reflect(rec.normal);
                Ray reflectRay(rec.point + rec.normal * 0.001f, reflectDir);
                reflected = rayColor(reflectRay, depth - 1) * rec.material.reflectivity;
            }

            return ambient + diffuse + reflected;
        }

        // Sky gradient
        float t = 0.5f * (ray.direction.y + 1.0f);
        return Vec3(1, 1, 1).mix(Vec3(0.5f, 0.7f, 1.0f), t);
    }

public:
    RayTracer(int w, int h) : width(w), height(h), maxDepth(5) {
        imageData.resize(width * height * 3);
        cameraPos = Vec3(0, 1, 5);
        lightPos = Vec3(5, 5, 5);
    }

    void setupScene() {
        scene.addSphere(Sphere(Vec3(0, -1000.5f, 0), 1000.0f,
            Material(Vec3(0.5f, 0.5f, 0.5f), 0.0f, 1.0f)));
        scene.addSphere(Sphere(Vec3(0, 0, 0), 0.5f,
            Material(Vec3(0.8f, 0.6f, 0.2f), 0.5f, 0.1f)));
        scene.addSphere(Sphere(Vec3(-1.2f, 0, 0), 0.5f,
            Material(Vec3(0.8f, 0.2f, 0.2f), 0.1f, 0.8f)));
        scene.addSphere(Sphere(Vec3(1.2f, 0, 0), 0.5f,
            Material(Vec3(0.2f, 0.2f, 0.8f), 0.3f, 0.5f)));
        scene.addSphere(Sphere(Vec3(0, 0.8f, 0), 0.3f,
            Material(Vec3(0.2f, 0.8f, 0.2f), 0.7f, 0.1f)));
    }

    void render() {
        float aspectRatio = (float)width / height;
        float viewportHeight = 2.0f;
        float viewportWidth = aspectRatio * viewportHeight;
        float focalLength = 1.0f;

        Vec3 horizontal(viewportWidth, 0, 0);
        Vec3 vertical(0, viewportHeight, 0);
        Vec3 lowerLeftCorner = cameraPos - horizontal / 2.0f - vertical / 2.0f - Vec3(0, 0, focalLength);

        for (int j = 0; j < height; ++j) {
            for (int i = 0; i < width; ++i) {
                float u = (float)i / (width - 1);
                float v = (float)(height - 1 - j) / (height - 1);
                Vec3 direction = lowerLeftCorner + horizontal * u + vertical * v - cameraPos;
                Ray ray(cameraPos, direction);
                Vec3 color = rayColor(ray, maxDepth);
                color = color.sqrtVec().clamp();

                int index = (j * width + i) * 3;
                imageData[index] = (unsigned char)(color.x * 255.99f);
                imageData[index + 1] = (unsigned char)(color.y * 255.99f);
                imageData[index + 2] = (unsigned char)(color.z * 255.99f);
            }
        }
    }

    const unsigned char* getImageData() const { return &imageData[0]; }
    int getWidth() const { return width; }
    int getHeight() const { return height; }
};

// Globals
RayTracer* g_rayTracer = nullptr;
GLuint g_texture = 0;
bool g_rendered = false;

// Window procedure
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CLOSE: PostQuitMessage(0); break;
        case WM_DESTROY: return 0;
        default: return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

// OpenGL setup
void InitOpenGL(HWND hwnd) {
    PIXELFORMATDESCRIPTOR pfd = {
        sizeof(PIXELFORMATDESCRIPTOR), 1,
        PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
        PFD_TYPE_RGBA, 32,
        0,0,0,0,0,0,0,0,0,0,0,0,0,
        24,8,0,
        PFD_MAIN_PLANE,0,0,0,0
    };

    HDC hdc = GetDC(hwnd);
    int pixelFormat = ChoosePixelFormat(hdc, &pfd);
    SetPixelFormat(hdc, pixelFormat, &pfd);

    HGLRC hrc = wglCreateContext(hdc);
    wglMakeCurrent(hdc, hrc);

    glEnable(GL_TEXTURE_2D);
    glGenTextures(1, &g_texture);
    glBindTexture(GL_TEXTURE_2D, g_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

// Render function
void Render(HWND hwnd) {
    HDC hdc = GetDC(hwnd);

    if (!g_rendered && g_rayTracer) {
        MessageBox(hwnd, "Rendering scene... This may take a few seconds. Click OK to start.",
                   "Ray Tracer", MB_OK);
        g_rayTracer->render();
        g_rendered = true;

        glBindTexture(GL_TEXTURE_2D, g_texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, g_rayTracer->getWidth(),
                     g_rayTracer->getHeight(), 0, GL_RGB, GL_UNSIGNED_BYTE,
                     g_rayTracer->getImageData());
    }

    glClear(GL_COLOR_BUFFER_BIT);
    glBegin(GL_QUADS);
        glTexCoord2f(0,0); glVertex2f(-1,-1);
        glTexCoord2f(1,0); glVertex2f( 1,-1);
        glTexCoord2f(1,1); glVertex2f( 1, 1);
        glTexCoord2f(0,1); glVertex2f(-1, 1);
    glEnd();

    SwapBuffers(hdc);
    ReleaseDC(hwnd, hdc);
}

// Main entry
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
    const char CLASS_NAME[] = "RayTracerWindow";

    WNDCLASS wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);

    RegisterClass(&wc);

    HWND hwnd = CreateWindowEx(0, CLASS_NAME, "Ray Tracer - OpenGL",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, 800, 600,
        NULL, NULL, hInstance, NULL);

    if (!hwnd) return 0;

    InitOpenGL(hwnd);

    g_rayTracer = new RayTracer(800, 600);
    g_rayTracer->setupScene();

    MSG msg = {};
    while (true) {
        if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) break;
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        Render(hwnd);
    }

    delete g_rayTracer;
    return 0;
}

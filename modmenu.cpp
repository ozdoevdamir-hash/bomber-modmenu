#include <jni.h>
#include <android/log.h>
#include <dlfcn.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <pthread.h>
#include <unistd.h>
#include <string>
#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_android.h"
#include "And64InlineHook.hpp"

#define TAG "ModMenu"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__)

typedef void* (*il2cpp_class_from_name_t)(void*, const char*, const char*);
typedef void* (*il2cpp_class_get_field_from_name_t)(void*, const char*);
typedef void (*il2cpp_field_set_value_t)(void*, void*, void*);
typedef void* (*il2cpp_domain_get_t)();
typedef void** (*il2cpp_domain_get_assemblies_t)(void*, size_t*);
typedef void* (*il2cpp_assembly_get_image_t)(void*);

il2cpp_class_from_name_t il2cpp_class_from_name = nullptr;
il2cpp_class_get_field_from_name_t il2cpp_class_get_field_from_name = nullptr;
il2cpp_field_set_value_t il2cpp_field_set_value = nullptr;

void* bomberClass = nullptr;
void* speedField = nullptr;
void* icedField = nullptr;
void* bombMaxField = nullptr;
void* explosionField = nullptr;
void* superExpField = nullptr;
void* canPushField = nullptr;
bool il2cppReady = false;

void init_il2cpp() {
    if (il2cppReady) return;
    void* handle = dlopen("libil2cpp.so", RTLD_LAZY);
    if (!handle) return;

    auto domain_get = (il2cpp_domain_get_t)dlsym(handle, "il2cpp_domain_get");
    auto assemblies_get = (il2cpp_domain_get_assemblies_t)dlsym(handle, "il2cpp_domain_get_assemblies");
    auto assembly_get_image = (il2cpp_assembly_get_image_t)dlsym(handle, "il2cpp_assembly_get_image");
    il2cpp_class_from_name = (il2cpp_class_from_name_t)dlsym(handle, "il2cpp_class_from_name");
    il2cpp_class_get_field_from_name = (il2cpp_class_get_field_from_name_t)dlsym(handle, "il2cpp_class_get_field_from_name");
    il2cpp_field_set_value = (il2cpp_field_set_value_t)dlsym(handle, "il2cpp_field_set_value");

    if (!domain_get || !assemblies_get || !il2cpp_class_from_name) return;

    void* domain = domain_get();
    size_t count = 0;
    void** assemblies = assemblies_get(domain, &count);
    void* image = nullptr;
    for (size_t i = 0; i < count; i++) {
        if (i == 2) { image = assembly_get_image(assemblies[i]); break; }
    }
    if (!image) return;

    bomberClass = il2cpp_class_from_name(image, "MalyaWka.PartyGames.Games.Bomber", "Bomber");
    if (!bomberClass) return;

    speedField = il2cpp_class_get_field_from_name(bomberClass, "speed");
    icedField = il2cpp_class_get_field_from_name(bomberClass, "_iced");
    bombMaxField = il2cpp_class_get_field_from_name(bomberClass, "_bombMax");
    explosionField = il2cpp_class_get_field_from_name(bomberClass, "_explosionLength");
    superExpField = il2cpp_class_get_field_from_name(bomberClass, "_superExplosion");
    canPushField = il2cpp_class_get_field_from_name(bomberClass, "_isPunching");

    il2cppReady = true;
    LOGI("IL2CPP ready");
}

float speedValue = 8.0f;
bool icedValue = false;
int bombsValue = 3;
int expLenValue = 3;
bool superExpValue = false;
bool canPushValue = true;
int selectedPlayer = 0;

typedef EGLBoolean (*eglSwapBuffers_t)(EGLDisplay, EGLSurface);
eglSwapBuffers_t orig_eglSwapBuffers = nullptr;
bool imguiInit = false;

// Touch state (будут обновляться из JNI)
float touchX = -1.0f, touchY = -1.0f;
bool touchDown = false;

EGLBoolean hook_eglSwapBuffers(EGLDisplay dpy, EGLSurface surface) {
    if (!imguiInit) {
        ImGui::CreateContext();
        ImGui_ImplOpenGL3_Init("#version 300 es");
        ImGui::StyleColorsDark();
        imguiInit = true;
    }

    ImGuiIO& io = ImGui::GetIO();
    io.MousePos = ImVec2(touchX, touchY);
    io.MouseDown[0] = touchDown;

    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();

    ImGui::Begin("Bomber ModMenu");
    ImGui::Text("Select Player:");
    ImGui::RadioButton("P1", &selectedPlayer, 0); ImGui::SameLine();
    ImGui::RadioButton("P2", &selectedPlayer, 1); ImGui::SameLine();
    ImGui::RadioButton("P3", &selectedPlayer, 2); ImGui::SameLine();
    ImGui::RadioButton("P4", &selectedPlayer, 3);

    ImGui::SliderFloat("Speed", &speedValue, 0.5f, 30.0f);
    ImGui::Checkbox("Ice", &icedValue);
    ImGui::SliderInt("Max Bombs", &bombsValue, 1, 20);
    ImGui::SliderInt("Explosion Length", &expLenValue, 1, 20);
    ImGui::Checkbox("Super Explosion", &superExpValue);
    ImGui::Checkbox("Can Push", &canPushValue);
    ImGui::End();

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    return orig_eglSwapBuffers(dpy, surface);
}

// JNI методы для касаний (вызывать из smali/Java)
extern "C" JNIEXPORT void JNICALL
Java_com_systheme_modmenu_TouchBridge_onTouch(JNIEnv* env, jclass clazz, jfloat x, jfloat y, jboolean down) {
    touchX = x;
    touchY = y;
    touchDown = down;
}

void* init_thread(void*) {
    sleep(5);
    init_il2cpp();
    // Хукаем eglSwapBuffers, когда libEGL уже загружена
    for (int i = 0; i < 30 && !orig_eglSwapBuffers; i++) {
        void* egl = dlopen("libEGL.so", RTLD_LAZY);
        if (egl) {
            void* sym = dlsym(egl, "eglSwapBuffers");
            if (sym) {
                And64InlineHook(sym, (void*)hook_eglSwapBuffers, (void**)&orig_eglSwapBuffers);
                LOGI("eglSwapBuffers hooked");
                break;
            }
        }
        sleep(1);
    }
    return nullptr;
}

__attribute__((constructor))
void modmenu_init() {
    LOGI("ModMenu loaded");
    pthread_t th;
    pthread_create(&th, nullptr, init_thread, nullptr);
}

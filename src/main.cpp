#include "main.hpp"

#include <vector>

#include "autohooks/shared/hooks.hpp"
//#include "beatsaber-hook/shared/utils/hooking.hpp"
#include "beatsaber-hook/shared/utils/il2cpp-functions.hpp"
#include "logger.hpp"
#include "modInfo.hpp"
#include "scotland2/shared/modloader.h"

#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/Transform.hpp"
#include "UnityEngine/Vector3.hpp"
#include "UnityEngine/PrimitiveType.hpp"
#include "UnityEngine/MeshRenderer.hpp"
#include "UnityEngine/Material.hpp"
#include "UnityEngine/Shader.hpp"
#include "UnityEngine/Color.hpp"
#include "UnityEngine/Time.hpp"
#include "UnityEngine/Mathf.hpp"
#include "UnityEngine/AudioListener.hpp"
#include "UnityEngine/FFTWindow.hpp"
#include "UnityEngine/Object.hpp"
#include "UnityEngine/BoxCollider.hpp"

#include "GlobalNamespace/MainFlowCoordinator.hpp"
#include "GlobalNamespace/SongPreviewPlayer.hpp"
#include "GlobalNamespace/LightWithIdManager.hpp"

using namespace UnityEngine;
using namespace GlobalNamespace;

std::vector<SafePtrUnity<GameObject>> visualizerPillars;
SafePtrUnity<GameObject> visualizerRoot;

void UpdatePillars() {
    if (!visualizerRoot || visualizerPillars.empty()) return;

    ArrayW<float> spectrum = ArrayW<float>(64);
    AudioListener::GetSpectrumData(spectrum, 0, FFTWindow::BlackmanHarris);

    float deltaTime = Time::get_deltaTime();
    float time = Time::get_time();

    for (int i = 0; i < visualizerPillars.size(); i++) {
        GameObject* pillar = visualizerPillars[i].ptr();
        if (!pillar) continue;

        int dataIndex = i * 2;
        if (dataIndex >= spectrum.size()) dataIndex = spectrum.size() - 1;

        float intensity = spectrum[dataIndex] * 60.0f;
        if (intensity < 0.1f) intensity = 0.1f;
        if (intensity > 7.0f) intensity = 7.0f;

        Vector3 currentScale = pillar->get_transform()->get_localScale();
        float newY = Mathf::Lerp(currentScale.y, intensity, deltaTime * 12.0f);
        pillar->get_transform()->set_localScale(Vector3(0.5f, newY, 0.5f));

        Vector3 currentPos = pillar->get_transform()->get_localPosition();
        pillar->get_transform()->set_localPosition(Vector3(currentPos.x, newY * 0.5f, currentPos.z));

        float hue = Mathf::Repeat((time * 0.2f) + (i * 0.1f), 1.0f);
        Color color = Color::HSVToRGB(hue, 1.0f, 1.0f);

        auto renderer = pillar->GetComponent<MeshRenderer*>();
        if(renderer && renderer->get_material()) {
             renderer->get_material()->set_color(color);
        }

        if (pillar->get_transform()->get_childCount() > 0) {
            Transform* child = pillar->get_transform()->GetChild(0);
            if (child) {
                auto childRenderer = child->GetComponent<MeshRenderer*>();
                if (childRenderer && childRenderer->get_material()) {
                    Color glowColor = color;
                    glowColor.a = 0.3f;
                    childRenderer->get_material()->set_color(glowColor);
                }
            }
        }
    }
}



//maybe wanna add in a next update?
//only add when ui <3

//MAKE_LATE_HOOK_MATCH(LightWithIdManager_SetColorForId, &LightWithIdManager::SetColorForId, void, LightWithIdManager* self, int lightId, Color color) {
//    if (UnityEngine::SceneManagement::SceneManager::GetActiveScene().get_name() != "GameCore") {
//        LightWithIdManager_SetColorForId(self, lightId, Color(0.0f, 0.0f, 0.0f, color.a));
//    } else {
//       LightWithIdManager_SetColorForId(self, lightId, color);
//    }
//}

MAKE_LATE_HOOK_MATCH(MainFlowCoordinator_DidActivate, &MainFlowCoordinator::DidActivate, void, MainFlowCoordinator* self, bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling) {
    MainFlowCoordinator_DidActivate(self, firstActivation, addedToHierarchy, screenSystemEnabling);

    if (firstActivation) {
        Logger.info("Initializing Visualizer Pillars...");

        if (visualizerRoot) Object::Destroy(visualizerRoot.ptr());

        visualizerRoot = GameObject::New_ctor("PillarVisualizerRoot");
        GameObject* env = GameObject::Find("DefaultMenuEnvironment");
        if (env) visualizerRoot->get_transform()->SetParent(env->get_transform());


        // neon - this is lwk stolen, i'm not sure if it works that great. but having the code in it doesn't hurt
        Shader* neonShader = Shader::Find("Sprites/Default");
        Material* neonMaterial = nullptr;
        neonMaterial = Material::New_ctor(neonShader);

        visualizerPillars.clear();
        for (int i = 0; i < 9; i++) {
            GameObject* cube = GameObject::CreatePrimitive(PrimitiveType::Cube);
            cube->get_transform()->SetParent(visualizerRoot->get_transform());
            cube->set_name(StringW("VisualizerPillar") + std::to_string(i));

            float spread = 1.5f;
            float x = (i - 4) * spread;
            float z = 12.0f + Mathf::Abs(x) * 0.4f;

            cube->get_transform()->set_localPosition(Vector3(x, 0.5f, z));
            cube->get_transform()->set_localScale(Vector3(0.5f, 1.0f, 0.5f));

            // apply it
            if (neonMaterial) {
                Material* mat = Object::Instantiate(neonMaterial);
                cube->GetComponent<MeshRenderer*>()->set_material(mat);
            }

            GameObject* glow = GameObject::CreatePrimitive(PrimitiveType::Cube);
            glow->set_name("GlowHalo");
            glow->get_transform()->SetParent(cube->get_transform());
            glow->get_transform()->set_localPosition(Vector3(0, 0, 0));
            glow->get_transform()->set_localScale(Vector3(1.4f, 1.05f, 1.4f));

            Object::Destroy(glow->GetComponent<BoxCollider*>());

            if (neonMaterial) {
                Material* mat = Object::Instantiate(neonMaterial);
                glow->GetComponent<MeshRenderer*>()->set_material(mat);
            }

            visualizerPillars.push_back(cube);
        }
    }
}

MAKE_LATE_HOOK_MATCH(SongPreviewPlayer_Update, &SongPreviewPlayer::Update, void, SongPreviewPlayer* self) {
    SongPreviewPlayer_Update(self);

    UpdatePillars();
}

/// @brief Called at the early stages of game loading
/// @param info The mod info.  Update this with your mod's info.
/// @return
MOD_EXPORT_FUNC void setup(CModInfo& info) {
    // Convert the mod info to a C struct and set that as the modloader info.
    info = modInfo.to_c();

    Logger.info("Completed setup!");
}

/// @brief Called early on in the game loading
/// @return
MOD_EXPORT_FUNC void load() {
    // Initialize il2cpp functions
    il2cpp_functions::Init();

    // Get the number of early hooks that will be installed.
    auto earlyHookCount = EARLY_HOOK_COUNT;

    // install early hooks
    if (earlyHookCount > 0) {
        Logger.info("Installing {} early hook{}", earlyHookCount, earlyHookCount == 0 || earlyHookCount > 1 ? "s" : "");
        INSTALL_EARLY_HOOKS();
        Logger.info("Finished installing early hook{}", earlyHookCount == 0 || earlyHookCount > 1 ? "s" : "");
    }
}

/// @brief Called later on in the game loading - a good time to install function hooks
/// @return
MOD_EXPORT_FUNC void late_load() {
    // Get the number of late hooks that will be installed.
    auto lateHookCount = LATE_HOOK_COUNT;


    //INSTALL_HOOK(Logger, MainMenuViewController_DidActivate);
    //Logger.info("Installed non autohook (MainMenuViewController_DidActivate)");
    // Install late hooks
    if (lateHookCount > 0) {
        Logger.info("Installing {} late hook{}", lateHookCount, lateHookCount > 1 ? "s" : "");
        INSTALL_LATE_HOOKS();
        Logger.info("Finished installing late hook{}", lateHookCount == 0 || lateHookCount > 1 ? "s" : "");
    }
}

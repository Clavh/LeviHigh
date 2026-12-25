#pragma once
#include "../Module.hpp"
#include <bedrocktools/sdk/Types.hpp>
#include <mutex>
#include <string>
#include <vector>

class UtilidadesModule : public Module {
public:
    UtilidadesModule();
    ~UtilidadesModule() override;
    void onInit() override;
    void onDisable() override;
    void onFrame() override;
    void loadConfig(const nlohmann::json& j) override;
    void saveConfig(nlohmann::json& j) override;
    void tick(void* localPlayer);
private:
    std::mutex m_mutex;
    std::vector<std::string> m_lines;
    bedrocktools::sdk::Vec3 m_last{};
    bedrocktools::sdk::Vec3 m_death{};
    const void* m_level = nullptr;
    bool m_hasDeath = false;
    int m_hurtTicks = 0;
    int m_contador = 0;
    int m_distanciaMaxima = 30000;
    int m_cadaTicks = 1;
    float hudPosX = 20.0f;
    float hudPosY = 120.0f;
    bool isHudModule = true;
    float m_size = 32.0f;
};

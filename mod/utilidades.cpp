#include "utilidades.hpp"
#include "modules/ModuleRegistry.hpp"
#include <bedrocktools/events/EventBus.hpp>
#include <bedrocktools/memory/Signatures.hpp>
#include <bedrocktools/sdk/world/Actor.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>

using ListaActores_t = std::vector<void*>(*)(const bedrocktools::sdk::Level*);
using EsJugador_t = bool(*)(void*);
static ListaActores_t s_lista = nullptr;
static EsJugador_t s_esJugador = nullptr;
static UtilidadesModule* s_mod = nullptr;

// La posicion de un jugador es la de sus ojos.
static constexpr float ALTURA_OJOS = 1.62f;

static float distancia(const bedrocktools::sdk::Vec3& a, const bedrocktools::sdk::Vec3& b) {
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return std::sqrt(x * x + y * y + z * z);
}

static std::string limpiar(const std::string& s) {
    std::string out;
    for (std::size_t i = 0; i < s.size() && out.size() < 40; ++i) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c == 0xC2 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xA7) { i += 2; continue; }
        if (c >= 0x20) out.push_back(s[i]);
    }
    return out;
}

static std::string coords(const bedrocktools::sdk::Vec3& p) {
    char b[96];
    std::snprintf(b, sizeof(b), "X %.1f  Y %.1f  Z %.1f", p.x, p.y - ALTURA_OJOS, p.z);
    return b;
}

UtilidadesModule::UtilidadesModule() : Module("Utilidades", "Top 3 cercanos y mi ultima muerte") {
    s_mod = this;
    masterEnabled = true;
    enabled = true;
}

UtilidadesModule::~UtilidadesModule() {
    if (s_mod == this) s_mod = nullptr;
}

void UtilidadesModule::onInit() {
    s_lista = reinterpret_cast<ListaActores_t>(bedrocktools::memory::resolve(bedrocktools::memory::SignatureId::LevelGetRuntimeActorList));
    s_esJugador = reinterpret_cast<EsJugador_t>(bedrocktools::memory::resolve(bedrocktools::memory::SignatureId::ActorIsPlayer));
    bedrocktools::events::bus().subscribe<bedrocktools::events::LocalPlayerTickEvent>([](auto& event) {
        if (s_mod && s_mod->enabled) s_mod->tick(event.player);
    });
}

void UtilidadesModule::tick(void* localPlayer) {
    if (!localPlayer) return;
    auto* yo = static_cast<bedrocktools::sdk::Player*>(localPlayer);
    const auto pos = yo->position();
    const auto* level = yo->level();

    if (level != m_level) {
        m_level = level;
        m_hasDeath = false;
        m_hurtTicks = 0;
        m_last = pos;
    }

    // Muerte aproximada: dano reciente seguido de un salto grande.
    if (yo->hurtTime() > 0) m_hurtTicks = 600;
    if (m_hurtTicks > 0) {
        --m_hurtTicks;
        if (distancia(pos, m_last) > 24.0f) {
            m_death = m_last;
            m_hasDeath = true;
            m_hurtTicks = 0;
        }
    }
    m_last = pos;

    // Rendimiento: actualizar la lista cada N ticks.
    if (++m_contador < m_cadaTicks) return;
    m_contador = 0;

    struct Cercano { std::string nombre; bedrocktools::sdk::Vec3 pos; float dist; };
    std::vector<Cercano> otros;
    if (level && s_lista && s_esJugador) {
        for (void* actor : s_lista(level)) {
            if (!actor || actor == localPlayer || !s_esJugador(actor)) continue;
            auto* p = static_cast<bedrocktools::sdk::Player*>(actor);
            const auto suPos = p->position();
            const float d = distancia(pos, suPos);
            if (d > static_cast<float>(m_distanciaMaxima)) continue;
            otros.push_back({limpiar(p->name()), suPos, d});
        }
    }
    std::sort(otros.begin(), otros.end(), [](const Cercano& a, const Cercano& b) { return a.dist < b.dist; });

    std::vector<std::string> lines;
    lines.push_back("Top 3 cercanos");
    for (std::size_t i = 0; i < otros.size() && i < 3; ++i) {
        char d[32];
        std::snprintf(d, sizeof(d), " (%.1f m)", otros[i].dist);
        lines.push_back(std::to_string(i + 1) + ". " + otros[i].nombre + d);
        lines.push_back("   " + coords(otros[i].pos));
    }
    if (otros.empty()) lines.push_back("Nadie en rango");
    lines.push_back(m_hasDeath ? "Mi muerte: " + coords(m_death) : std::string("Mi muerte: sin registro"));

    std::lock_guard<std::mutex> lock(m_mutex);
    m_lines.swap(lines);
}

void UtilidadesModule::onDisable() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_lines.clear();
}

void UtilidadesModule::onFrame() {
    if (!enabled) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<PLModMenu_DrawCommand> cmds;
    float y = hudPosY;
    for (const auto& line : m_lines) {
        PLModMenu_DrawCommand t = {};
        t.type = PL_DRAW_TEXT;
        t.x = hudPosX;
        t.y = y;
        t.w = 0.f;
        t.h = m_size;
        t.size = m_size;
        t.color = 0xFFFFFFFF;
        t.text = line.c_str();
        cmds.push_back(t);
        y += m_size + 6.0f;
    }
    submitDrawCommands(moduleId, cmds);
}

void UtilidadesModule::loadConfig(const nlohmann::json& j) {
    Module::loadConfig(j);
    if (j.contains("hudPosX")) hudPosX = j["hudPosX"].get<float>();
    if (j.contains("hudPosY")) hudPosY = j["hudPosY"].get<float>();
    if (j.contains("m_size")) m_size = j["m_size"].get<float>();
    if (j.contains("distanciaMaxima")) m_distanciaMaxima = std::max(16, j["distanciaMaxima"].get<int>());
    if (j.contains("actualizarCadaTicks")) m_cadaTicks = std::max(1, j["actualizarCadaTicks"].get<int>());
}

void UtilidadesModule::saveConfig(nlohmann::json& j) {
    Module::saveConfig(j);
    j["hudPosX"] = hudPosX;
    j["hudPosY"] = hudPosY;
    j["isHudModule"] = isHudModule;
    j["m_size"] = m_size;
    j["distanciaMaxima"] = m_distanciaMaxima;
    j["actualizarCadaTicks"] = m_cadaTicks;
}

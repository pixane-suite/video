// Plugin CLAP d'essai de Pixane Video (pour les essais seulement, jamais livré) : « Gain d'essai », un paramètre
// « Gain » en dB (-24 à +24, 0 de base), état enregistré. Compilé en essai-gain.clap.
#include <clap/clap.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

struct Gain {
    clap_plugin_t plugin{};
    const clap_host_t *hote = nullptr;
    double db = 0;
};

const char *const FONCTIONS[] = {CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_STEREO, nullptr};
const clap_plugin_descriptor_t DESCRIPTION = {CLAP_VERSION, "net.pixane.essai.gain", "Gain d'essai", "Pixane",
                                              "", "", "", "1.0", "Essai", FONCTIONS};

Gain *de(const clap_plugin_t *p) { return static_cast<Gain *>(p->plugin_data); }

void appliquerEvenements(Gain *g, const clap_input_events_t *in)
{
    for (uint32_t i = 0, n = in ? in->size(in) : 0; i < n; ++i) {
        const clap_event_header_t *h = in->get(in, i);
        if (h->space_id == CLAP_CORE_EVENT_SPACE_ID && h->type == CLAP_EVENT_PARAM_VALUE) {
            const auto *e = reinterpret_cast<const clap_event_param_value_t *>(h);
            if (e->param_id == 0)
                g->db = e->value;
        }
    }
}

const clap_plugin_params_t PARAMS = {
    [](const clap_plugin_t *) -> uint32_t { return 1; },
    [](const clap_plugin_t *, uint32_t i, clap_param_info_t *info) {
        if (i != 0)
            return false;
        std::memset(info, 0, sizeof *info);
        info->id = 0;
        info->flags = CLAP_PARAM_IS_AUTOMATABLE;
        std::strcpy(info->name, "Gain");
        info->min_value = -24;
        info->max_value = 24;
        info->default_value = 0;
        return true;
    },
    [](const clap_plugin_t *p, clap_id id, double *v) {
        if (id != 0)
            return false;
        *v = de(p)->db;
        return true;
    },
    [](const clap_plugin_t *, clap_id, double v, char *t, uint32_t n) {
        std::snprintf(t, n, "%.1f dB", v);
        return true;
    },
    [](const clap_plugin_t *, clap_id, const char *t, double *v) {
        *v = std::atof(t);
        return true;
    },
    [](const clap_plugin_t *p, const clap_input_events_t *in, const clap_output_events_t *) { appliquerEvenements(de(p), in); }};

const clap_plugin_state_t ETAT = {
    [](const clap_plugin_t *p, const clap_ostream_t *s) {
        const double v = de(p)->db;
        return s->write(s, &v, sizeof v) == sizeof v;
    },
    [](const clap_plugin_t *p, const clap_istream_t *s) {
        double v = 0;
        if (s->read(s, &v, sizeof v) != sizeof v)
            return false;
        de(p)->db = v;
        return true;
    }};

const clap_plugin_audio_ports_t PORTS = {
    [](const clap_plugin_t *, bool) -> uint32_t { return 1; },
    [](const clap_plugin_t *, uint32_t i, bool entree, clap_audio_port_info_t *info) {
        if (i != 0)
            return false;
        std::memset(info, 0, sizeof *info);
        info->id = entree ? 0 : 1;
        std::strcpy(info->name, "Principal");
        info->flags = CLAP_AUDIO_PORT_IS_MAIN;
        info->channel_count = 2;
        info->port_type = CLAP_PORT_STEREO;
        info->in_place_pair = CLAP_INVALID_ID;
        return true;
    }};

const clap_plugin_t *creer(const clap_host_t *hote)
{
    auto *g = new Gain;
    g->hote = hote;
    g->plugin.desc = &DESCRIPTION;
    g->plugin.plugin_data = g;
    g->plugin.init = [](const clap_plugin_t *) { return true; };
    g->plugin.destroy = [](const clap_plugin_t *p) { delete de(p); };
    g->plugin.activate = [](const clap_plugin_t *, double, uint32_t, uint32_t) { return true; };
    g->plugin.deactivate = [](const clap_plugin_t *) {};
    g->plugin.start_processing = [](const clap_plugin_t *) { return true; };
    g->plugin.stop_processing = [](const clap_plugin_t *) {};
    g->plugin.reset = [](const clap_plugin_t *) {};
    g->plugin.process = [](const clap_plugin_t *p, const clap_process_t *pr) -> clap_process_status {
        Gain *g = de(p);
        appliquerEvenements(g, pr->in_events);
        const float k = float(std::pow(10.0, g->db / 20));
        const auto &e = pr->audio_inputs[0];
        const auto &s = pr->audio_outputs[0];
        for (uint32_t c = 0; c < s.channel_count; ++c)
            for (uint32_t i = 0; i < pr->frames_count; ++i)
                s.data32[c][i] = e.data32[c < e.channel_count ? c : 0][i] * k;
        return CLAP_PROCESS_CONTINUE;
    };
    g->plugin.get_extension = [](const clap_plugin_t *, const char *id) -> const void * {
        if (!std::strcmp(id, CLAP_EXT_PARAMS))
            return &PARAMS;
        if (!std::strcmp(id, CLAP_EXT_STATE))
            return &ETAT;
        if (!std::strcmp(id, CLAP_EXT_AUDIO_PORTS))
            return &PORTS;
        return nullptr;
    };
    g->plugin.on_main_thread = [](const clap_plugin_t *) {};
    return &g->plugin;
}

const clap_plugin_factory_t USINE = {
    [](const clap_plugin_factory_t *) -> uint32_t { return 1; },
    [](const clap_plugin_factory_t *, uint32_t i) -> const clap_plugin_descriptor_t * { return i == 0 ? &DESCRIPTION : nullptr; },
    [](const clap_plugin_factory_t *, const clap_host_t *h, const char *id) -> const clap_plugin_t * {
        return std::strcmp(id, DESCRIPTION.id) ? nullptr : creer(h);
    }};

} // namespace

extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry = {
    CLAP_VERSION, [](const char *) { return true; }, [] {},
    [](const char *id) -> const void * { return !std::strcmp(id, CLAP_PLUGIN_FACTORY_ID) ? &USINE : nullptr; }};

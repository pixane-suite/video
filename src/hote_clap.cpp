// Plugins CLAP (en-têtes de free-audio/clap, MIT).
#include "hote_son.h"

#include <clap/clap.h>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <map>
#include <mutex>

namespace {

std::wstring large(const std::string &s)
{
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), nullptr, 0);
    std::wstring w(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), w.data(), n);
    return w;
}

// bibliothèques chargées (une par fichier, partagée par les instances ; init / deinit une seule fois)
struct Bibliotheque {
    HMODULE module = nullptr;
    const clap_plugin_entry_t *entree = nullptr;
    int utilisations = 0;
};
std::mutex verrouBib;
std::map<std::string, Bibliotheque> bibliotheques;

const clap_plugin_entry_t *prendre(const std::string &chemin, std::string &err)
{
    std::lock_guard<std::mutex> g(verrouBib);
    Bibliotheque &b = bibliotheques[chemin];
    if (!b.module) {
        b.module = LoadLibraryW(large(chemin).c_str());
        if (!b.module) {
            bibliotheques.erase(chemin);
            err = "fichier illisible";
            return nullptr;
        }
        b.entree = reinterpret_cast<const clap_plugin_entry_t *>(GetProcAddress(b.module, "clap_entry"));
        if (!b.entree || !clap_version_is_compatible(b.entree->clap_version) || !b.entree->init(chemin.c_str())) {
            FreeLibrary(b.module);
            bibliotheques.erase(chemin);
            err = "pas un plugin CLAP";
            return nullptr;
        }
    }
    ++b.utilisations;
    return b.entree;
}

void rendre(const std::string &chemin)
{
    std::lock_guard<std::mutex> g(verrouBib);
    auto it = bibliotheques.find(chemin);
    if (it == bibliotheques.end() || --it->second.utilisations > 0)
        return;
    it->second.entree->deinit();
    FreeLibrary(it->second.module);
    bibliotheques.erase(it);
}

bool estEffet(const clap_plugin_descriptor_t *d)
{
    bool effet = false, instrument = false;
    for (const char *const *f = d->features; f && *f; ++f) {
        effet = effet || !std::strcmp(*f, CLAP_PLUGIN_FEATURE_AUDIO_EFFECT);
        instrument = instrument || !std::strcmp(*f, CLAP_PLUGIN_FEATURE_INSTRUMENT);
    }
    return effet || !instrument;
}

// événements « valeur d'un paramètre » envoyés au plugin
struct ListeEntree {
    clap_input_events_t api{};
    std::vector<clap_event_param_value_t> e;
    ListeEntree()
    {
        api.ctx = this;
        api.size = [](const clap_input_events_t *l) { return uint32_t(static_cast<const ListeEntree *>(l->ctx)->e.size()); };
        api.get = [](const clap_input_events_t *l, uint32_t i) -> const clap_event_header_t * {
            return &static_cast<const ListeEntree *>(l->ctx)->e[i].header;
        };
    }
};

clap_output_events_t sortieVide()
{
    clap_output_events_t s{};
    s.try_push = [](const clap_output_events_t *, const clap_event_header_t *) { return true; };
    return s;
}

class InstanceClap : public hoteson::Instance
{
public:
    ~InstanceClap() override
    {
        fermerFenetre();
        if (plugin) {
            if (enTraitement)
                plugin->stop_processing(plugin);
            if (actif)
                plugin->deactivate(plugin);
            plugin->destroy(plugin);
            plugin = nullptr;
        }
        if (entree)
            rendre(chemin);
    }

    bool demarrer(const std::string &ch, const std::string &id, double frequence, int canaux, int bloc, std::string &err)
    {
        chemin = ch;
        entree = prendre(chemin, err);
        if (!entree)
            return false;
        const auto *usine = static_cast<const clap_plugin_factory_t *>(entree->get_factory(CLAP_PLUGIN_FACTORY_ID));
        if (!usine) {
            err = "pas de plugin dans le fichier";
            return false;
        }
        hote.clap_version = CLAP_VERSION;
        hote.host_data = this;
        hote.name = "Pixane Video";
        hote.vendor = "Pixane";
        hote.url = "https://github.com/pixane-suite";
        hote.version = "1";
        hote.get_extension = &InstanceClap::extension;
        hote.request_restart = [](const clap_host_t *) {};
        hote.request_process = [](const clap_host_t *) {};
        hote.request_callback = [](const clap_host_t *h) { static_cast<InstanceClap *>(h->host_data)->rappel = true; };
        plugin = usine->create_plugin(usine, &hote, id.c_str());
        if (!plugin || !plugin->init(plugin)) {
            if (plugin)
                plugin->destroy(plugin);
            plugin = nullptr;
            err = "le plugin ne démarre pas";
            return false;
        }
        params = static_cast<const clap_plugin_params_t *>(plugin->get_extension(plugin, CLAP_EXT_PARAMS));
        etats = static_cast<const clap_plugin_state_t *>(plugin->get_extension(plugin, CLAP_EXT_STATE));
        gui = static_cast<const clap_plugin_gui_t *>(plugin->get_extension(plugin, CLAP_EXT_GUI));
        canauxEntree = canauxSortie = canaux;
        if (const auto *ports = static_cast<const clap_plugin_audio_ports_t *>(plugin->get_extension(plugin, CLAP_EXT_AUDIO_PORTS))) {
            clap_audio_port_info_t info{};
            canauxEntree = ports->count(plugin, true) > 0 && ports->get(plugin, 0, true, &info) ? int(info.channel_count) : 0;
            canauxSortie = ports->count(plugin, false) > 0 && ports->get(plugin, 0, false, &info) ? int(info.channel_count) : 0;
        }
        if (canauxSortie < 1) {
            err = "pas de sortie audio";
            return false;
        }
        blocMax = bloc;
        tamponsEntree.assign(size_t(std::max(canauxEntree, 1)), std::vector<float>(size_t(bloc)));
        tamponsSortie.assign(size_t(canauxSortie), std::vector<float>(size_t(bloc)));
        for (auto &t : tamponsEntree)
            ptrEntree.push_back(t.data());
        for (auto &t : tamponsSortie)
            ptrSortie.push_back(t.data());
        if (!plugin->activate(plugin, frequence, 1, uint32_t(bloc))) {
            err = "réglage du son refusé";
            return false;
        }
        actif = true;
        enTraitement = plugin->start_processing(plugin);
        return true;
    }

    bool chargerEtat(const std::string &o) override
    {
        if (!etats || o.empty())
            return false;
        struct Lecture {
            const std::string *o;
            size_t pos = 0;
        } l{&o};
        clap_istream_t in{};
        in.ctx = &l;
        in.read = [](const clap_istream_t *s, void *buf, uint64_t n) -> int64_t {
            auto *l = static_cast<Lecture *>(s->ctx);
            const size_t k = std::min<size_t>(size_t(n), l->o->size() - l->pos);
            std::memcpy(buf, l->o->data() + l->pos, k);
            l->pos += k;
            return int64_t(k);
        };
        return etats->load(plugin, &in);
    }

    std::string etat() override
    {
        appliquerAttente();
        std::string o;
        if (!etats)
            return o;
        clap_ostream_t out{};
        out.ctx = &o;
        out.write = [](const clap_ostream_t *s, const void *buf, uint64_t n) -> int64_t {
            static_cast<std::string *>(s->ctx)->append(static_cast<const char *>(buf), size_t(n));
            return int64_t(n);
        };
        if (!etats->save(plugin, &out))
            o.clear();
        return o;
    }

    void traiter(float *x, int n, int canaux) override
    {
        if (n <= 0 || n > blocMax || canaux <= 0)
            return;
        if (!enTraitement)
            enTraitement = plugin->start_processing(plugin);
        for (int c = 0; c < canauxEntree; ++c) {
            const int de = std::min(c, canaux - 1);
            for (int i = 0; i < n; ++i)
                tamponsEntree[size_t(c)][size_t(i)] = x[i * canaux + de];
        }
        lancer(uint32_t(n));
        for (int c = 0; c < canaux; ++c) {
            const float *b = ptrSortie[size_t(std::min(c, canauxSortie - 1))];
            for (int i = 0; i < n; ++i)
                x[i * canaux + c] = b[i];
        }
    }

    void reprendre() override
    {
        if (plugin)
            plugin->reset(plugin);
        temps = 0;
    }

    std::vector<hoteson::Parametre> parametres() override
    {
        std::vector<hoteson::Parametre> l;
        if (!params)
            return l;
        for (uint32_t i = 0, n = params->count(plugin); i < n; ++i) {
            clap_param_info_t info{};
            if (!params->get_info(plugin, i, &info) || (info.flags & (CLAP_PARAM_IS_HIDDEN | CLAP_PARAM_IS_READONLY)))
                continue;
            double v = info.default_value;
            params->get_value(plugin, info.id, &v);
            const double ecart = info.max_value - info.min_value;
            hoteson::Parametre p;
            p.id = info.id;
            p.nom = info.name;
            p.defaut = ecart > 0 ? (info.default_value - info.min_value) / ecart : 0;
            p.valeur = ecart > 0 ? (v - info.min_value) / ecart : 0;
            p.pas = (info.flags & CLAP_PARAM_IS_STEPPED) ? int(std::lround(ecart)) : 0;
            bornes[info.id] = {info.min_value, info.max_value};
            l.push_back(p);
        }
        return l;
    }

    void reglerParametre(uint32_t id, double v) override
    {
        auto b = bornes.find(id);
        if (b == bornes.end()) {
            parametres();
            b = bornes.find(id);
            if (b == bornes.end())
                return;
        }
        clap_event_param_value_t e{};
        e.header.size = sizeof(e);
        e.header.type = CLAP_EVENT_PARAM_VALUE;
        e.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        e.param_id = id;
        e.note_id = -1;
        e.port_index = -1;
        e.channel = -1;
        e.key = -1;
        e.value = b->second.first + v * (b->second.second - b->second.first);
        std::lock_guard<std::mutex> g(verrou);
        enAttente.push_back(e);
    }

    std::string texte(uint32_t id, double v) override
    {
        auto b = bornes.find(id);
        if (!params || b == bornes.end())
            return {};
        char t[256] = {};
        if (!params->value_to_text(plugin, id, b->second.first + v * (b->second.second - b->second.first), t, sizeof t))
            return {};
        return t;
    }

    bool aFenetre() override { return gui && gui->is_api_supported(plugin, CLAP_WINDOW_API_WIN32, false); }

    bool ouvrirFenetre(void *hwnd, int &l, int &h) override
    {
        if (!aFenetre() || !gui->create(plugin, CLAP_WINDOW_API_WIN32, false))
            return false;
        fenetre = true;
        uint32_t w = 0, ht = 0;
        if (gui->get_size(plugin, &w, &ht)) {
            l = int(w);
            h = int(ht);
        }
        clap_window_t f{};
        f.api = CLAP_WINDOW_API_WIN32;
        f.win32 = hwnd;
        if (!gui->set_parent(plugin, &f))
            return false;
        gui->show(plugin);
        return true;
    }

    void fermerFenetre() override
    {
        if (!fenetre)
            return;
        gui->hide(plugin);
        gui->destroy(plugin);
        fenetre = false;
    }

    void tache() override
    {
        if (rappel.exchange(false))
            plugin->on_main_thread(plugin);
        appliquerAttente();
    }

private:
    static const void *extension(const clap_host_t *h, const char *id)
    {
        auto *self = static_cast<InstanceClap *>(h->host_data);
        if (!std::strcmp(id, CLAP_EXT_GUI))
            return &self->hoteGui;
        if (!std::strcmp(id, CLAP_EXT_STATE))
            return &self->hoteEtat;
        if (!std::strcmp(id, CLAP_EXT_PARAMS))
            return &self->hoteParams;
        return nullptr;
    }

    void lancer(uint32_t n)
    {
        ListeEntree evenements;
        {
            std::lock_guard<std::mutex> g(verrou);
            evenements.e.swap(enAttente);
        }
        clap_output_events_t sortie = sortieVide();
        clap_audio_buffer_t e{}, s{};
        e.data32 = ptrEntree.data();
        e.channel_count = uint32_t(canauxEntree);
        s.data32 = ptrSortie.data();
        s.channel_count = uint32_t(canauxSortie);
        clap_process_t p{};
        p.steady_time = int64_t(temps);
        p.frames_count = n;
        p.audio_inputs = &e;
        p.audio_inputs_count = canauxEntree > 0 ? 1 : 0;
        p.audio_outputs = &s;
        p.audio_outputs_count = 1;
        p.in_events = &evenements.api;
        p.out_events = &sortie;
        plugin->process(plugin, &p);
        temps += n;
    }

    // sans son (fenêtre de réglage) : réglages passés par « flush » (ou un petit bloc de silence)
    void appliquerAttente()
    {
        if (!plugin)
            return;
        bool vide;
        {
            std::lock_guard<std::mutex> g(verrou);
            vide = enAttente.empty();
        }
        if (vide && !vider)
            return;
        vider = false;
        if (params && !enTraitement) {
            ListeEntree evenements;
            {
                std::lock_guard<std::mutex> g(verrou);
                evenements.e.swap(enAttente);
            }
            clap_output_events_t sortie = sortieVide();
            params->flush(plugin, &evenements.api, &sortie);
            return;
        }
        for (auto &t : tamponsEntree)
            std::fill(t.begin(), t.begin() + std::min(32, blocMax), 0.0f);
        lancer(uint32_t(std::min(32, blocMax)));
    }

    std::string chemin;
    const clap_plugin_entry_t *entree = nullptr;
    const clap_plugin_t *plugin = nullptr;
    const clap_plugin_params_t *params = nullptr;
    const clap_plugin_state_t *etats = nullptr;
    const clap_plugin_gui_t *gui = nullptr;
    clap_host_t hote{};
    clap_host_gui_t hoteGui{
        [](const clap_host_t *) {},
        [](const clap_host_t *h, uint32_t w, uint32_t ht) {
            auto *self = static_cast<InstanceClap *>(h->host_data);
            if (self->redimensionner)
                self->redimensionner(int(w), int(ht));
            return true;
        },
        [](const clap_host_t *) { return true; },
        [](const clap_host_t *) { return true; },
        [](const clap_host_t *, bool) {}};
    clap_host_state_t hoteEtat{[](const clap_host_t *h) {
        if (auto *self = static_cast<InstanceClap *>(h->host_data); self->modifie)
            self->modifie();
    }};
    clap_host_params_t hoteParams{
        [](const clap_host_t *h, clap_param_rescan_flags) {
            if (auto *self = static_cast<InstanceClap *>(h->host_data); self->modifie)
                self->modifie();
        },
        [](const clap_host_t *, clap_id, clap_param_clear_flags) {},
        [](const clap_host_t *h) { static_cast<InstanceClap *>(h->host_data)->vider = true; }};
    std::vector<std::vector<float>> tamponsEntree, tamponsSortie;
    std::vector<float *> ptrEntree, ptrSortie;
    std::map<uint32_t, std::pair<double, double>> bornes;
    std::mutex verrou;
    std::vector<clap_event_param_value_t> enAttente;
    std::atomic<bool> rappel{false}, vider{false};
    int canauxEntree = 0, canauxSortie = 0, blocMax = 0;
    uint64_t temps = 0;
    bool actif = false, enTraitement = false, fenetre = false;
};

} // namespace

namespace hoteson {

std::vector<Description> decrireClap(const std::string &chemin, std::string *erreur)
{
    std::vector<Description> l;
    std::string err;
    const clap_plugin_entry_t *e = prendre(chemin, err);
    if (!e) {
        if (erreur)
            *erreur = err;
        return l;
    }
    if (const auto *u = static_cast<const clap_plugin_factory_t *>(e->get_factory(CLAP_PLUGIN_FACTORY_ID)))
        for (uint32_t i = 0, n = u->get_plugin_count(u); i < n; ++i) {
            const clap_plugin_descriptor_t *d = u->get_plugin_descriptor(u, i);
            if (!d || !estEffet(d))
                continue;
            std::string cat;
            for (const char *const *f = d->features; f && *f; ++f)
                cat += (cat.empty() ? "" : "|") + std::string(*f);
            l.push_back({"clap", chemin, d->id, d->name ? d->name : d->id, d->vendor ? d->vendor : "", cat});
        }
    rendre(chemin);
    return l;
}

std::unique_ptr<Instance> creerClap(const std::string &chemin, const std::string &id, double frequence, int canaux,
                                    int blocMax, std::string *erreur)
{
    auto i = std::make_unique<InstanceClap>();
    std::string err;
    if (!i->demarrer(chemin, id, frequence, canaux, blocMax, err)) {
        if (erreur)
            *erreur = err;
        return nullptr;
    }
    return i;
}

} // namespace hoteson

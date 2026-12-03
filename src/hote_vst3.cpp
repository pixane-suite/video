// Plugins VST3 : kit de Steinberg (MIT), classes d'hôte de public.sdk/source/vst/hosting.
#include "hote_son.h"

#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "public.sdk/source/vst/hosting/plugprovider.h"
#include "public.sdk/source/vst/hosting/processdata.h"
#include "public.sdk/source/vst/utility/stringconvert.h"
#include "pluginterfaces/base/funknownimpl.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/vst/vstspeaker.h"

#include <cstring>
#include <mutex>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace {

// contexte d'hôte donné à tous les plugins (une fois par processus)
void preparerHote()
{
    static std::once_flag fait;
    std::call_once(fait, [] { PluginContextFactory::instance().setPluginContext(new HostApplication); });
}

class Gestionnaire : public U::Implements<U::Directly<IComponentHandler>>
{
public:
    std::function<void(ParamID, ParamValue)> edition;
    tresult PLUGIN_API beginEdit(ParamID) override { return kResultOk; }
    tresult PLUGIN_API performEdit(ParamID id, ParamValue v) override
    {
        if (edition)
            edition(id, v);
        return kResultOk;
    }
    tresult PLUGIN_API endEdit(ParamID) override { return kResultOk; }
    tresult PLUGIN_API restartComponent(int32) override { return kResultOk; }
};

class Cadre : public U::Implements<U::Directly<IPlugFrame>>
{
public:
    std::function<void(int, int)> taille;
    tresult PLUGIN_API resizeView(IPlugView *vue, ViewRect *r) override
    {
        if (!vue || !r)
            return kInvalidArgument;
        if (taille)
            taille(r->getWidth(), r->getHeight());
        vue->onSize(r);
        return kResultTrue;
    }
};

void ecrireU32(std::string &s, uint32_t v)
{
    s.append(reinterpret_cast<const char *>(&v), 4);
}

class InstanceVst3 : public hoteson::Instance
{
public:
    ~InstanceVst3() override
    {
        fermerFenetre();
        if (processeur && actif) {
            processeur->setProcessing(false);
            composant->setActive(false);
        }
        if (controleur)
            controleur->setComponentHandler(nullptr);
        donnees.unprepare();
        processeur = nullptr;
        composant = nullptr;
        controleur = nullptr;
        fournisseur = nullptr;
        module = nullptr;
    }

    bool demarrer(const std::string &chemin, const std::string &id, double frequence, int canaux, int bloc, std::string &err)
    {
        preparerHote();
        module = VST3::Hosting::Module::create(chemin, err);
        if (!module)
            return false;
        const auto uid = VST3::UID::fromString(id);
        if (!uid) {
            err = "identifiant illisible";
            return false;
        }
        const auto usine = module->getFactory();
        VST3::Hosting::ClassInfo trouvee;
        bool ok = false;
        for (const auto &ci : usine.classInfos())
            if (ci.ID() == *uid) {
                trouvee = ci;
                ok = true;
            }
        if (!ok) {
            err = "plugin absent du fichier";
            return false;
        }
        fournisseur = owned(new PlugProvider(usine, trouvee, true));
        if (!fournisseur->initialize()) {
            err = "le plugin ne démarre pas";
            return false;
        }
        composant = fournisseur->getComponentPtr();
        controleur = fournisseur->getControllerPtr();
        processeur = FUnknownPtr<IAudioProcessor>(composant);
        if (!composant || !processeur) {
            err = "pas un effet audio";
            return false;
        }
        gestionnaire = owned(new Gestionnaire);
        gestionnaire->edition = [this](ParamID p, ParamValue v) {
            {
                std::lock_guard<std::mutex> g(verrou);
                enAttente.emplace_back(p, v);
            }
            if (modifie)
                modifie();
        };
        if (controleur)
            controleur->setComponentHandler(gestionnaire);

        // bus principaux : mono ou stéréo comme la piste ; les autres bus restent comme le plugin les veut
        const int32 nEntrees = composant->getBusCount(kAudio, kInput), nSorties = composant->getBusCount(kAudio, kOutput);
        if (nSorties < 1) {
            err = "pas de sortie audio";
            return false;
        }
        const SpeakerArrangement voulu = canaux == 1 ? SpeakerArr::kMono : SpeakerArr::kStereo;
        std::vector<SpeakerArrangement> e(static_cast<size_t>(nEntrees)), s(static_cast<size_t>(nSorties));
        for (int32 i = 0; i < nEntrees; ++i)
            processeur->getBusArrangement(kInput, i, e[size_t(i)]);
        for (int32 i = 0; i < nSorties; ++i)
            processeur->getBusArrangement(kOutput, i, s[size_t(i)]);
        if (nEntrees > 0)
            e[0] = voulu;
        s[0] = voulu;
        processeur->setBusArrangements(e.data(), nEntrees, s.data(), nSorties);
        if (nEntrees > 0) {
            composant->activateBus(kAudio, kInput, 0, true);
            SpeakerArrangement a = 0;
            processeur->getBusArrangement(kInput, 0, a);
            canauxEntree = SpeakerArr::getChannelCount(a);
        }
        composant->activateBus(kAudio, kOutput, 0, true);
        SpeakerArrangement a = 0;
        processeur->getBusArrangement(kOutput, 0, a);
        canauxSortie = SpeakerArr::getChannelCount(a);
        if (canauxSortie < 1) {
            err = "sortie sans canal";
            return false;
        }
        ProcessSetup reglage{kRealtime, kSample32, bloc, frequence};
        if (processeur->setupProcessing(reglage) != kResultOk) {
            err = "réglage du son refusé";
            return false;
        }
        blocMax = bloc;
        donnees.prepare(*composant, bloc, kSample32);
        donnees.inputParameterChanges = &entrees;
        donnees.outputParameterChanges = &sorties;
        contexte.sampleRate = frequence;
        contexte.tempo = 120;
        contexte.timeSigNumerator = 4;
        contexte.timeSigDenominator = 4;
        contexte.state = ProcessContext::kPlaying | ProcessContext::kTempoValid | ProcessContext::kTimeSigValid;
        donnees.processContext = &contexte;
        composant->setActive(true);
        processeur->setProcessing(true);
        actif = true;
        return true;
    }

    bool chargerEtat(const std::string &o) override
    {
        if (o.size() < 12 || o.compare(0, 4, "PXV3") != 0)
            return false;
        uint32_t la = 0, lb = 0;
        std::memcpy(&la, o.data() + 4, 4);
        if (8 + size_t(la) + 4 > o.size())
            return false;
        std::memcpy(&lb, o.data() + 8 + la, 4);
        if (12 + size_t(la) + lb > o.size())
            return false;
        std::string a = o.substr(8, la), b = o.substr(12 + la, lb);
        MemoryStream sa(a.data(), TSize(a.size()));
        const bool ok = composant->setState(&sa) == kResultOk;
        if (controleur) {
            sa.seek(0, IBStream::kIBSeekSet, nullptr);
            controleur->setComponentState(&sa);
            if (!b.empty()) {
                MemoryStream sb(b.data(), TSize(b.size()));
                controleur->setState(&sb);
            }
        }
        return ok;
    }

    std::string etat() override
    {
        appliquerAttente();
        MemoryStream sa, sb;
        composant->getState(&sa);
        if (controleur)
            controleur->getState(&sb);
        std::string o = "PXV3";
        ecrireU32(o, uint32_t(sa.getSize()));
        o.append(sa.getData(), size_t(sa.getSize()));
        ecrireU32(o, uint32_t(sb.getSize()));
        o.append(sb.getData(), size_t(sb.getSize()));
        return o;
    }

    void traiter(float *x, int n, int canaux) override
    {
        if (n <= 0 || n > blocMax || canaux <= 0)
            return;
        prendreAttente();
        if (donnees.numInputs > 0)
            for (int c = 0; c < canauxEntree; ++c) {
                float *b = donnees.inputs[0].channelBuffers32[c];
                const int de = std::min(c, canaux - 1);
                for (int i = 0; i < n; ++i)
                    b[i] = x[i * canaux + de];
            }
        donnees.numSamples = n;
        processeur->process(donnees);
        for (int c = 0; c < canaux; ++c) {
            const float *b = donnees.outputs[0].channelBuffers32[std::min(c, canauxSortie - 1)];
            for (int i = 0; i < n; ++i)
                x[i * canaux + c] = b[i];
        }
        entrees.clearQueue();
        sorties.clearQueue();
        contexte.projectTimeSamples += n;
        contexte.continousTimeSamples += n;
    }

    void reprendre() override
    {
        if (!actif)
            return;
        processeur->setProcessing(false);
        composant->setActive(false);
        composant->setActive(true);
        processeur->setProcessing(true);
        contexte.projectTimeSamples = 0;
    }

    std::vector<hoteson::Parametre> parametres() override
    {
        std::vector<hoteson::Parametre> l;
        if (!controleur)
            return l;
        for (int32 i = 0, n = controleur->getParameterCount(); i < n; ++i) {
            ParameterInfo info{};
            if (controleur->getParameterInfo(i, info) != kResultOk)
                continue;
            if (info.flags & (ParameterInfo::kIsReadOnly | ParameterInfo::kIsHidden | ParameterInfo::kIsProgramChange))
                continue;
            hoteson::Parametre p;
            p.id = info.id;
            p.nom = VST3::StringConvert::convert(info.title);
            p.unite = VST3::StringConvert::convert(info.units);
            p.defaut = info.defaultNormalizedValue;
            p.valeur = controleur->getParamNormalized(info.id);
            p.pas = info.stepCount;
            l.push_back(p);
        }
        return l;
    }

    void reglerParametre(uint32_t id, double v) override
    {
        if (controleur)
            controleur->setParamNormalized(id, v);
        std::lock_guard<std::mutex> g(verrou);
        enAttente.emplace_back(id, v);
    }

    std::string texte(uint32_t id, double v) override
    {
        String128 s{};
        if (!controleur || controleur->getParamStringByValue(id, v, s) != kResultOk)
            return {};
        return VST3::StringConvert::convert(s);
    }

    bool aFenetre() override
    {
        if (!controleur)
            return false;
        if (!vue)
            vue = owned(controleur->createView(ViewType::kEditor));
        return vue && vue->isPlatformTypeSupported(kPlatformTypeHWND) == kResultTrue;
    }

    bool ouvrirFenetre(void *hwnd, int &l, int &h) override
    {
        if (!aFenetre())
            return false;
        cadre = owned(new Cadre);
        cadre->taille = [this](int w, int ht) {
            if (redimensionner)
                redimensionner(w, ht);
        };
        vue->setFrame(cadre);
        if (vue->attached(hwnd, kPlatformTypeHWND) != kResultOk)
            return false;
        ViewRect r;
        if (vue->getSize(&r) == kResultOk) {
            l = r.getWidth();
            h = r.getHeight();
        }
        return true;
    }

    void fermerFenetre() override
    {
        if (!vue)
            return;
        vue->removed();
        vue->setFrame(nullptr);
        vue = nullptr;
        cadre = nullptr;
    }

    void tache() override { appliquerAttente(); }

private:
    // réglages venus de la fenêtre du plugin ou du fil principal : passés au processeur au prochain bloc
    void prendreAttente()
    {
        std::lock_guard<std::mutex> g(verrou);
        for (const auto &[p, v] : enAttente) {
            int32 i = 0;
            if (IParamValueQueue *q = entrees.addParameterData(p, i)) {
                int32 j = 0;
                q->addPoint(0, v, j);
            }
        }
        enAttente.clear();
    }
    // sans son (fenêtre de réglage) : un bloc vide pour que le processeur prenne les réglages (son état les garde)
    void appliquerAttente()
    {
        bool vide = true;
        {
            std::lock_guard<std::mutex> g(verrou);
            vide = enAttente.empty();
        }
        if (vide || !actif)
            return;
        prendreAttente();
        donnees.numSamples = 0;
        processeur->process(donnees);
        entrees.clearQueue();
        sorties.clearQueue();
    }

    VST3::Hosting::Module::Ptr module;
    IPtr<PlugProvider> fournisseur;
    IPtr<IComponent> composant;
    IPtr<IEditController> controleur;
    IPtr<IAudioProcessor> processeur;
    IPtr<Gestionnaire> gestionnaire;
    IPtr<Cadre> cadre;
    IPtr<IPlugView> vue;
    HostProcessData donnees;
    ParameterChanges entrees, sorties;
    ProcessContext contexte{};
    std::mutex verrou;
    std::vector<std::pair<ParamID, ParamValue>> enAttente;
    int canauxEntree = 0, canauxSortie = 0, blocMax = 0;
    bool actif = false;
};

} // namespace

namespace hoteson {

std::vector<Description> decrireVst3(const std::string &chemin, std::string *erreur)
{
    preparerHote();
    std::string err;
    std::vector<Description> l;
    const auto m = VST3::Hosting::Module::create(chemin, err);
    if (!m) {
        if (erreur)
            *erreur = err;
        return l;
    }
    for (const auto &ci : m->getFactory().classInfos()) {
        if (ci.category() != kVstAudioEffectClass)
            continue;
        const std::string sous = ci.subCategoriesString();
        if (sous.find("Instrument") != std::string::npos && sous.find("Fx") == std::string::npos)
            continue;
        l.push_back({"vst3", chemin, ci.ID().toString(), ci.name(), ci.vendor(), sous});
    }
    return l;
}

std::unique_ptr<Instance> creerVst3(const std::string &chemin, const std::string &id, double frequence, int canaux,
                                    int blocMax, std::string *erreur)
{
    auto i = std::make_unique<InstanceVst3>();
    std::string err;
    if (!i->demarrer(chemin, id, frequence, canaux, blocMax, err)) {
        if (erreur)
            *erreur = err;
        return nullptr;
    }
    return i;
}

} // namespace hoteson

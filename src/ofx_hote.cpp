#include "ofx_hote.h"
#include "hdr_normal.h"
#include "image_calcul.h"
#include <type_traits>

#include "ofxCore.h"
#include "ofxImageEffect.h"
#include "ofxPixels.h"

// ordre imposé par HostSupport (comme dans son exemple hostDemo)
#include "ofxhBinary.h"
#include "ofxhPropertySuite.h"
#include "ofxhClip.h"
#include "ofxhParam.h"
#include "ofxhMemory.h"
#include "ofxhImageEffect.h"
#include "ofxhPluginAPICache.h"
#include "ofxhPluginCache.h"
#include "ofxhHost.h"
#include "ofxhImageEffectAPI.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>

namespace ofx {

namespace {

namespace H = OFX::Host;
namespace HE = OFX::Host::ImageEffect;
namespace HP = OFX::Host::Param;

class Effet;

// ------------------------------------------------------------------ hôte

class Hote : public HE::Host
{
public:
    Hote()
    {
        _properties.setIntProperty(kOfxPropAPIVersion, 1, 0);
        _properties.setIntProperty(kOfxPropAPIVersion, 4, 1);
        _properties.setStringProperty(kOfxPropName, "fr.pixane.video");
        _properties.setStringProperty(kOfxPropLabel, "Pixane Video");
        _properties.setIntProperty(kOfxPropVersion, 1, 0);
        _properties.setIntProperty(kOfxPropVersion, 0, 1);
        _properties.setStringProperty(kOfxPropVersionLabel, "1.0");
        _properties.setIntProperty(kOfxImageEffectHostPropIsBackground, 0);
        _properties.setIntProperty(kOfxImageEffectPropSupportsOverlays, 0);
        _properties.setIntProperty(kOfxImageEffectPropSupportsMultiResolution, 0);
        _properties.setIntProperty(kOfxImageEffectPropSupportsTiles, 0);
        _properties.setIntProperty(kOfxImageEffectPropTemporalClipAccess, 0);
        _properties.setStringProperty(kOfxImageEffectPropSupportedComponents, kOfxImageComponentRGBA, 0);
        _properties.setStringProperty(kOfxImageEffectPropSupportedContexts, kOfxImageEffectContextFilter, 0);
        _properties.setStringProperty(kOfxImageEffectPropSupportedPixelDepths, kOfxBitDepthFloat, 0);
        _properties.setStringProperty(kOfxImageEffectPropSupportedPixelDepths, kOfxBitDepthShort, 1);
        _properties.setStringProperty(kOfxImageEffectPropSupportedPixelDepths, kOfxBitDepthByte, 2);
        _properties.setIntProperty(kOfxImageEffectPropSupportsMultipleClipDepths, 0);
        _properties.setIntProperty(kOfxImageEffectPropSupportsMultipleClipPARs, 0);
        _properties.setIntProperty(kOfxImageEffectPropSetableFrameRate, 0);
        _properties.setIntProperty(kOfxImageEffectPropSetableFielding, 0);
        _properties.setIntProperty(kOfxParamHostPropSupportsCustomInteract, 0);
        _properties.setIntProperty(kOfxParamHostPropSupportsStringAnimation, 0);
        _properties.setIntProperty(kOfxParamHostPropSupportsChoiceAnimation, 0);
        _properties.setIntProperty(kOfxParamHostPropSupportsBooleanAnimation, 0);
        _properties.setIntProperty(kOfxParamHostPropSupportsCustomAnimation, 0);
        _properties.setIntProperty(kOfxParamHostPropMaxParameters, -1);
        _properties.setIntProperty(kOfxParamHostPropMaxPages, 0);
        _properties.setIntProperty(kOfxParamHostPropPageRowColumnCount, 0, 0);
        _properties.setIntProperty(kOfxParamHostPropPageRowColumnCount, 0, 1);
    }
    HE::Instance *newInstance(void *, HE::ImageEffectPlugin *plugin, HE::Descriptor &desc, const std::string &context) override;
    HE::Descriptor *makeDescriptor(HE::ImageEffectPlugin *plugin) override { return new HE::Descriptor(plugin); }
    HE::Descriptor *makeDescriptor(const HE::Descriptor &racine, HE::ImageEffectPlugin *plugin) override
    {
        return new HE::Descriptor(racine, plugin);
    }
    HE::Descriptor *makeDescriptor(const std::string &dossier, HE::ImageEffectPlugin *plugin) override
    {
        return new HE::Descriptor(dossier, plugin);
    }
    OfxStatus vmessage(const char *, const char *, const char *, va_list) override { return kOfxStatOK; }
    OfxStatus setPersistentMessage(const char *, const char *, const char *, va_list) override { return kOfxStatOK; }
    OfxStatus clearPersistentMessage() override { return kOfxStatOK; }
};

// ------------------------------------------------------------------ images

class Image : public HE::Image
{
public:
    Image(HE::ClipInstance &clip, std::vector<uint8_t> &&donnees, int l, int h, int octetsParLigne)
        : HE::Image(clip, 1, 1, nullptr, OfxRectI{0, 0, l, h}, OfxRectI{0, 0, l, h}, octetsParLigne, kOfxImageFieldNone, "")
        , m_donnees(std::move(donnees))
    {
        setPointerProperty(kOfxImagePropData, m_donnees.data());
    }
    std::vector<uint8_t> &donnees() { return m_donnees; }

private:
    std::vector<uint8_t> m_donnees;
};

int octetsParCanal(const std::string &profondeur)
{
    if (profondeur == kOfxBitDepthFloat)
        return 4;
    if (profondeur == kOfxBitDepthShort)
        return 2;
    return 1;
}

// RGBA 8 bits (haut en bas) -> profondeur du plugin (bas en haut, comme OpenFX)
std::vector<uint8_t> versOfx(const uint8_t *px, int l, int h, int oc)
{
    std::vector<uint8_t> d(size_t(l) * h * 4 * oc);
    for (int y = 0; y < h; ++y) {
        const uint8_t *s = px + size_t(h - 1 - y) * l * 4;
        uint8_t *o = d.data() + size_t(y) * l * 4 * oc;
        if (oc == 1)
            std::memcpy(o, s, size_t(l) * 4);
        else if (oc == 2)
            for (int i = 0; i < l * 4; ++i)
                reinterpret_cast<uint16_t *>(o)[i] = uint16_t(s[i] * 257);
        else
            for (int i = 0; i < l * 4; ++i)
                reinterpret_cast<float *>(o)[i] = s[i] / 255.0f;
    }
    return d;
}

// Image « float » (0 à 1), pour une vidéo HDR
std::vector<uint8_t> versOfx(const float *px, int l, int h, int oc)
{
    std::vector<uint8_t> d(size_t(l) * h * 4 * oc);
    image::parLignes(h, size_t(l) * h, [&](int a, int b) {
        for (int y = a; y < b; ++y) {
            const float *s = px + size_t(h - 1 - y) * l * 4;
            uint8_t *o = d.data() + size_t(y) * l * 4 * oc;
            for (int i = 0; i < l * 4; ++i)
                if (oc == 4)
                    reinterpret_cast<float *>(o)[i] = s[i];
                else if (oc == 2)
                    reinterpret_cast<uint16_t *>(o)[i] = uint16_t(std::clamp(s[i], 0.0f, 1.0f) * 65535.0f + 0.5f);
                else
                    o[i] = uint8_t(std::clamp(s[i], 0.0f, 1.0f) * 255.0f + 0.5f);
        }
    });
    return d;
}

void depuisOfx(const uint8_t *d, float *px, int l, int h, int oc)
{
    image::parLignes(h, size_t(l) * h, [&](int a, int b) {
        for (int y = a; y < b; ++y) {
            float *o = px + size_t(h - 1 - y) * l * 4;
            const uint8_t *s = d + size_t(y) * l * 4 * oc;
            for (int i = 0; i < l * 4; ++i) {
                const float v = oc == 4 ? reinterpret_cast<const float *>(s)[i] : oc == 2 ? reinterpret_cast<const uint16_t *>(s)[i] / 65535.0f : s[i] / 255.0f;
                o[i] = std::isfinite(v) ? v : 0.0f;
            }
        }
    });
}

void depuisOfx(const uint8_t *d, uint8_t *px, int l, int h, int oc)
{
    for (int y = 0; y < h; ++y) {
        uint8_t *o = px + size_t(h - 1 - y) * l * 4;
        const uint8_t *s = d + size_t(y) * l * 4 * oc;
        if (oc == 1)
            std::memcpy(o, s, size_t(l) * 4);
        else if (oc == 2)
            for (int i = 0; i < l * 4; ++i)
                o[i] = uint8_t((reinterpret_cast<const uint16_t *>(s)[i] + 128) / 257);
        else
            for (int i = 0; i < l * 4; ++i)
                o[i] = uint8_t(std::clamp(reinterpret_cast<const float *>(s)[i], 0.0f, 1.0f) * 255.0f + 0.5f);
    }
}

// ------------------------------------------------------------------ clips

class Clip : public HE::ClipInstance
{
public:
    Clip(Effet *effet, HE::ClipDescriptor *desc);
    const std::string &getUnmappedBitDepth() const override
    {
        static const std::string v(kOfxBitDepthFloat);
        return v;
    }
    const std::string &getUnmappedComponents() const override
    {
        static const std::string v(kOfxImageComponentRGBA);
        return v;
    }
    const std::string &getPremult() const override
    {
        static const std::string v(kOfxImageUnPreMultiplied);
        return v;
    }
    double getAspectRatio() const override { return 1; }
    double getFrameRate() const override { return 25; }
    void getFrameRange(double &a, double &b) const override
    {
        a = 0;
        b = 1e7;
    }
    const std::string &getFieldOrder() const override
    {
        static const std::string v(kOfxImageFieldNone);
        return v;
    }
    bool getConnected() const override { return true; }
    double getUnmappedFrameRate() const override { return 25; }
    void getUnmappedFrameRange(double &a, double &b) const override { getFrameRange(a, b); }
    bool getContinuousSamples() const override { return false; }
    HE::Image *getImage(OfxTime temps, const OfxRectD *) override;
    OfxRectD getRegionOfDefinition(OfxTime) const override;

    Image *sortie = nullptr; // image rendue (clip « Output »)

private:
    Effet *m_effet;
    std::string m_nom;
};

// ------------------------------------------------------------------ paramètres : valeurs gardées dans l'effet

struct Valeurs {
    std::map<std::string, std::vector<double>> nombres;
    std::map<std::string, std::string> textes;
};

template<class Base>
class Param : public Base
{
public:
    Param(Valeurs &v, HP::Descriptor &d)
        : Base(d)
        , m_v(v)
        , m_nom(d.getName())
    {
        auto &n = m_v.nombres[m_nom];
        if (n.empty()) {
            const int dim = std::max(1, d.getProperties().getDimension(kOfxParamPropDefault));
            for (int i = 0; i < dim; ++i)
                n.push_back(d.getProperties().getStringProperty(kOfxParamPropType).empty() ? 0 : lireDefaut(d, i));
        }
    }

protected:
    static double lireDefaut(HP::Descriptor &d, int i)
    {
        const H::Property::Set &p = d.getProperties();
        if (HP::isIntParam(d.getType()) || d.getType() == kOfxParamTypeBoolean || d.getType() == kOfxParamTypeChoice)
            return p.getIntProperty(kOfxParamPropDefault, i);
        if (d.getType() == kOfxParamTypeString || d.getType() == kOfxParamTypeCustom || d.getType() == kOfxParamTypePushButton
            || d.getType() == kOfxParamTypeGroup || d.getType() == kOfxParamTypePage)
            return 0;
        return p.getDoubleProperty(kOfxParamPropDefault, i);
    }
    double val(int i) const
    {
        const auto &n = m_v.nombres[m_nom];
        return i < int(n.size()) ? n[i] : 0;
    }
    void mettre(int i, double x)
    {
        auto &n = m_v.nombres[m_nom];
        if (int(n.size()) <= i)
            n.resize(i + 1);
        n[i] = x;
    }
    Valeurs &m_v;
    std::string m_nom;
};

class Reel : public Param<HP::DoubleInstance>
{
public:
    using Param::Param;
    OfxStatus get(double &x) override { return x = val(0), kOfxStatOK; }
    OfxStatus get(OfxTime, double &x) override { return get(x); }
    OfxStatus set(double x) override { return mettre(0, x), kOfxStatOK; }
    OfxStatus set(OfxTime, double x) override { return set(x); }
    OfxStatus derive(OfxTime, double &x) override { return x = 0, kOfxStatOK; }
    OfxStatus integrate(OfxTime a, OfxTime b, double &x) override { return x = val(0) * (b - a), kOfxStatOK; }
};
class Entier : public Param<HP::IntegerInstance>
{
public:
    using Param::Param;
    OfxStatus get(int &x) override { return x = int(std::lround(val(0))), kOfxStatOK; }
    OfxStatus get(OfxTime, int &x) override { return get(x); }
    OfxStatus set(int x) override { return mettre(0, x), kOfxStatOK; }
    OfxStatus set(OfxTime, int x) override { return set(x); }
};
class Case : public Param<HP::BooleanInstance>
{
public:
    using Param::Param;
    OfxStatus get(bool &x) override { return x = val(0) > 0.5, kOfxStatOK; }
    OfxStatus get(OfxTime, bool &x) override { return get(x); }
    OfxStatus set(bool x) override { return mettre(0, x ? 1 : 0), kOfxStatOK; }
    OfxStatus set(OfxTime, bool x) override { return set(x); }
};
class Choix : public Param<HP::ChoiceInstance>
{
public:
    using Param::Param;
    OfxStatus get(int &x) override { return x = int(std::lround(val(0))), kOfxStatOK; }
    OfxStatus get(OfxTime, int &x) override { return get(x); }
    OfxStatus set(int x) override { return mettre(0, x), kOfxStatOK; }
    OfxStatus set(OfxTime, int x) override { return set(x); }
};
class Rvba : public Param<HP::RGBAInstance>
{
public:
    using Param::Param;
    OfxStatus get(double &r, double &g, double &b, double &a) override
    {
        r = val(0), g = val(1), b = val(2), a = val(3);
        return kOfxStatOK;
    }
    OfxStatus get(OfxTime, double &r, double &g, double &b, double &a) override { return get(r, g, b, a); }
    OfxStatus set(double r, double g, double b, double a) override
    {
        mettre(0, r), mettre(1, g), mettre(2, b), mettre(3, a);
        return kOfxStatOK;
    }
    OfxStatus set(OfxTime, double r, double g, double b, double a) override { return set(r, g, b, a); }
};
class Rvb : public Param<HP::RGBInstance>
{
public:
    using Param::Param;
    OfxStatus get(double &r, double &g, double &b) override
    {
        r = val(0), g = val(1), b = val(2);
        return kOfxStatOK;
    }
    OfxStatus get(OfxTime, double &r, double &g, double &b) override { return get(r, g, b); }
    OfxStatus set(double r, double g, double b) override
    {
        mettre(0, r), mettre(1, g), mettre(2, b);
        return kOfxStatOK;
    }
    OfxStatus set(OfxTime, double r, double g, double b) override { return set(r, g, b); }
};
class Reel2D : public Param<HP::Double2DInstance>
{
public:
    using Param::Param;
    OfxStatus get(double &a, double &b) override { return a = val(0), b = val(1), kOfxStatOK; }
    OfxStatus get(OfxTime, double &a, double &b) override { return get(a, b); }
    OfxStatus set(double a, double b) override { return mettre(0, a), mettre(1, b), kOfxStatOK; }
    OfxStatus set(OfxTime, double a, double b) override { return set(a, b); }
};
class Entier2D : public Param<HP::Integer2DInstance>
{
public:
    using Param::Param;
    OfxStatus get(int &a, int &b) override { return a = int(val(0)), b = int(val(1)), kOfxStatOK; }
    OfxStatus get(OfxTime, int &a, int &b) override { return get(a, b); }
    OfxStatus set(int a, int b) override { return mettre(0, a), mettre(1, b), kOfxStatOK; }
    OfxStatus set(OfxTime, int a, int b) override { return set(a, b); }
};
class Reel3D : public Param<HP::Double3DInstance>
{
public:
    using Param::Param;
    OfxStatus get(double &a, double &b, double &c) override { return a = val(0), b = val(1), c = val(2), kOfxStatOK; }
    OfxStatus get(OfxTime, double &a, double &b, double &c) override { return get(a, b, c); }
    OfxStatus set(double a, double b, double c) override { return mettre(0, a), mettre(1, b), mettre(2, c), kOfxStatOK; }
    OfxStatus set(OfxTime, double a, double b, double c) override { return set(a, b, c); }
};
class Entier3D : public Param<HP::Integer3DInstance>
{
public:
    using Param::Param;
    OfxStatus get(int &a, int &b, int &c) override { return a = int(val(0)), b = int(val(1)), c = int(val(2)), kOfxStatOK; }
    OfxStatus get(OfxTime, int &a, int &b, int &c) override { return get(a, b, c); }
    OfxStatus set(int a, int b, int c) override { return mettre(0, a), mettre(1, b), mettre(2, c), kOfxStatOK; }
    OfxStatus set(OfxTime, int a, int b, int c) override { return set(a, b, c); }
};
class Texte : public HP::StringInstance
{
public:
    Texte(Valeurs &v, HP::Descriptor &d)
        : HP::StringInstance(d)
        , m_v(v)
        , m_nom(d.getName())
    {
        if (!m_v.textes.count(m_nom))
            m_v.textes[m_nom] = d.getProperties().getStringProperty(kOfxParamPropDefault);
    }
    OfxStatus get(std::string &s) override { return s = m_v.textes[m_nom], kOfxStatOK; }
    OfxStatus get(OfxTime, std::string &s) override { return get(s); }
    OfxStatus set(const char *s) override { return m_v.textes[m_nom] = s ? s : "", kOfxStatOK; }
    OfxStatus set(OfxTime, const char *s) override { return set(s); }

private:
    Valeurs &m_v;
    std::string m_nom;
};
class Bouton : public HP::PushbuttonInstance
{
public:
    explicit Bouton(HP::Descriptor &d) : HP::PushbuttonInstance(d) {}
};

// ------------------------------------------------------------------ effet (instance d'un plugin)

class Effet : public HE::Instance
{
public:
    Effet(HE::ImageEffectPlugin *plugin, HE::Descriptor &desc, const std::string &contexte)
        : HE::Instance(plugin, desc, contexte, false)
    {
    }
    const std::string &getDefaultOutputFielding() const override
    {
        static const std::string v(kOfxImageFieldNone);
        return v;
    }
    HE::ClipInstance *newClipInstance(HE::Instance *, HE::ClipDescriptor *d, int) override { return new Clip(this, d); }
    OfxStatus vmessage(const char *, const char *, const char *, va_list) override { return kOfxStatOK; }
    OfxStatus setPersistentMessage(const char *, const char *, const char *, va_list) override { return kOfxStatOK; }
    OfxStatus clearPersistentMessage() override { return kOfxStatOK; }
    void getProjectSize(double &x, double &y) const override { x = l, y = h; }
    void getProjectOffset(double &x, double &y) const override { x = y = 0; }
    void getProjectExtent(double &x, double &y) const override { x = l, y = h; }
    double getProjectPixelAspectRatio() const override { return 1; }
    double getEffectDuration() const override { return 1e7; }
    double getFrameRate() const override { return 25; }
    double getFrameRecursive() const override { return temps; }
    void getRenderScaleRecursive(double &x, double &y) const override { x = y = 1; }
    HP::Instance *newParam(const std::string &, HP::Descriptor &d) override
    {
        const std::string &t = d.getType();
        if (t == kOfxParamTypeDouble) return new Reel(valeurs, d);
        if (t == kOfxParamTypeInteger) return new Entier(valeurs, d);
        if (t == kOfxParamTypeBoolean) return new Case(valeurs, d);
        if (t == kOfxParamTypeChoice) return new Choix(valeurs, d);
        if (t == kOfxParamTypeRGBA) return new Rvba(valeurs, d);
        if (t == kOfxParamTypeRGB) return new Rvb(valeurs, d);
        if (t == kOfxParamTypeDouble2D) return new Reel2D(valeurs, d);
        if (t == kOfxParamTypeInteger2D) return new Entier2D(valeurs, d);
        if (t == kOfxParamTypeDouble3D) return new Reel3D(valeurs, d);
        if (t == kOfxParamTypeInteger3D) return new Entier3D(valeurs, d);
        if (t == kOfxParamTypeString || t == kOfxParamTypeCustom) return new Texte(valeurs, d);
        if (t == kOfxParamTypePushButton) return new Bouton(d);
        if (t == kOfxParamTypeGroup) return new HP::GroupInstance(d, this);
        if (t == kOfxParamTypePage) return new HP::PageInstance(d, this);
        return nullptr;
    }
    OfxStatus editBegin(const std::string &) override { return kOfxStatOK; }
    OfxStatus editEnd() override { return kOfxStatOK; }
    void progressStart(const std::string &, const std::string &) override {}
    void progressEnd() override {}
    bool progressUpdate(double) override { return true; }
    double timeLineGetTime() override { return temps; }
    void timeLineGotoTime(double) override {}
    void timeLineGetBounds(double &a, double &b) override { a = 0, b = 1e7; }

    Valeurs valeurs;
    int l = 0, h = 0;
    double temps = 0;
    const float *sourceFine = nullptr; // la même en « float » (0 à 1), pour une vidéo HDR
    const uint8_t *source = nullptr; // image d'entrée (RGBA 8 bits, haut en bas)
};

Clip::Clip(Effet *effet, HE::ClipDescriptor *desc)
    : HE::ClipInstance(effet, *desc)
    , m_effet(effet)
    , m_nom(desc->getName())
{
}

OfxRectD Clip::getRegionOfDefinition(OfxTime) const
{
    return OfxRectD{0, 0, double(m_effet->l), double(m_effet->h)};
}

HE::Image *Clip::getImage(OfxTime, const OfxRectD *)
{
    const int oc = octetsParCanal(getPixelDepth());
    const int l = m_effet->l, h = m_effet->h;
    if (m_nom == kOfxImageEffectOutputClipName) {
        if (!sortie)
            sortie = new Image(*this, std::vector<uint8_t>(size_t(l) * h * 4 * oc), l, h, l * 4 * oc);
        sortie->addReference();
        return sortie;
    }
    if (!m_effet->source && !m_effet->sourceFine)
        return nullptr;
    return new Image(*this, m_effet->sourceFine ? versOfx(m_effet->sourceFine, l, h, oc) : versOfx(m_effet->source, l, h, oc), l, h, l * 4 * oc);
}

HE::Instance *Hote::newInstance(void *, HE::ImageEffectPlugin *plugin, HE::Descriptor &desc, const std::string &contexte)
{
    return new Effet(plugin, desc, contexte);
}

// ------------------------------------------------------------------ catalogue et instances gardées

struct Etat {
    std::mutex verrou;
    std::unique_ptr<Effet> effet;
    bool pret = false;
};

struct Global {
    std::recursive_mutex verrou;
    std::unique_ptr<Hote> hote;
    std::unique_ptr<HE::PluginCache> cache;
    std::vector<Plugin> liste;
    bool cherche = false;
    std::map<std::string, std::unique_ptr<Etat>> etats; // une instance par plugin
};

Global &global()
{
    static Global g;
    return g;
}

std::string dossierCache()
{
    const char *d = std::getenv("LOCALAPPDATA");
    return d ? std::string(d) + "\\Pixane\\ofx-cache.xml" : std::string();
}

double nombre(const H::Property::Set &p, const char *nom, int i, double defaut)
{
    if (!p.fetchProperty(nom))
        return defaut;
    if (p.fetchProperty(nom)->getType() == H::Property::eInt)
        return p.getIntProperty(nom, i);
    return p.getDoubleProperty(nom, i);
}

Parametre decrire(HP::Descriptor &d)
{
    Parametre p;
    p.nom = d.getName();
    p.libelle = d.getLabel().empty() ? p.nom : d.getLabel();
    const std::string &t = d.getType();
    const H::Property::Set &pr = d.getProperties();
    p.type = t == kOfxParamTypeInteger ? Type::Entier : t == kOfxParamTypeBoolean ? Type::Case : t == kOfxParamTypeChoice ? Type::Choix
           : t == kOfxParamTypeRGB ? Type::Couleur : t == kOfxParamTypeRGBA ? Type::CouleurAlpha : t == kOfxParamTypeDouble2D ? Type::Reel2D
           : t == kOfxParamTypeInteger2D ? Type::Entier2D : Type::Reel;
    p.dimensions = std::max(1, pr.getDimension(kOfxParamPropDefault));
    for (int i = 0; i < p.dimensions; ++i)
        p.defaut.push_back(nombre(pr, kOfxParamPropDefault, i, 0));
    if (p.type == Type::Choix)
        for (int i = 0; i < pr.getDimension(kOfxParamPropChoiceOption); ++i)
            p.choix.push_back(pr.getStringProperty(kOfxParamPropChoiceOption, i));
    if (p.type == Type::Couleur || p.type == Type::CouleurAlpha || p.type == Type::Case) {
        p.min = 0, p.max = 1;
        return p;
    }
    // bornes d'affichage, sinon bornes, sinon autour de la valeur par défaut
    double a = nombre(pr, kOfxParamPropDisplayMin, 0, -1e300), b = nombre(pr, kOfxParamPropDisplayMax, 0, 1e300);
    if (!(b > a) || b - a > 1e6) {
        a = nombre(pr, kOfxParamPropMin, 0, -1e300), b = nombre(pr, kOfxParamPropMax, 0, 1e300);
    }
    if (!(b > a) || b - a > 1e6) {
        const double v = std::abs(p.defaut.empty() ? 0 : p.defaut[0]);
        a = std::min(0.0, p.defaut.empty() ? 0 : p.defaut[0]);
        b = std::max(1.0, v * 2);
    }
    p.min = a, p.max = b;
    return p;
}

bool utilisable(const std::string &t)
{
    return t == kOfxParamTypeDouble || t == kOfxParamTypeInteger || t == kOfxParamTypeBoolean || t == kOfxParamTypeChoice
           || t == kOfxParamTypeRGB || t == kOfxParamTypeRGBA || t == kOfxParamTypeDouble2D || t == kOfxParamTypeInteger2D;
}

void chercher(Global &g)
{
    g.liste.clear();
    g.etats.clear();
    g.cache.reset();
    H::PluginCache::clearPluginCache();
    g.hote = std::make_unique<Hote>();
    H::PluginCache *pc = H::PluginCache::getPluginCache();
    pc->setCacheVersion("PixaneVideoV1");
    g.cache = std::make_unique<HE::PluginCache>(*g.hote);
    g.cache->registerInCache(*pc);
    const std::string fichier = dossierCache();
    if (!fichier.empty()) {
        std::ifstream f(fichier);
        if (f)
            pc->readCache(f);
    }
    pc->scanPluginFiles();
    if (!fichier.empty()) {
        std::ofstream f(fichier);
        if (f)
            pc->writePluginCache(f);
    }
    for (HE::ImageEffectPlugin *pl : g.cache->getPlugins()) {
        if (!pl->getContexts().count(kOfxImageEffectContextFilter))
            continue;
        HE::Descriptor *d = nullptr;
        try {
            d = pl->getContext(kOfxImageEffectContextFilter);
        } catch (...) {
            d = nullptr;
        }
        if (!d)
            continue;
        Plugin p;
        p.id = pl->getIdentifier();
        p.libelle = d->getLabel().empty() ? p.id : d->getLabel();
        p.groupe = d->getPluginGrouping();
        for (HP::Descriptor *pd : d->getParamList()) {
            if (!utilisable(pd->getType()) || pd->getProperties().getIntProperty(kOfxParamPropSecret))
                continue;
            p.parametres.push_back(decrire(*pd));
        }
        g.liste.push_back(std::move(p));
    }
    std::sort(g.liste.begin(), g.liste.end(), [](const Plugin &a, const Plugin &b) {
        return a.groupe != b.groupe ? a.groupe < b.groupe : a.libelle < b.libelle;
    });
    g.cherche = true;
}

} // namespace

int Plugin::nombreValeurs() const
{
    int n = 0;
    for (const Parametre &p : parametres)
        n += p.dimensions;
    return n;
}

const std::vector<Plugin> &plugins()
{
    Global &g = global();
    std::lock_guard v(g.verrou);
    if (!g.cherche)
        chercher(g);
    return g.liste;
}

void rechercher()
{
    Global &g = global();
    std::lock_guard v(g.verrou);
    chercher(g);
}

const Plugin *plugin(const std::string &id)
{
    for (const Plugin &p : plugins())
        if (p.id == id)
            return &p;
    return nullptr;
}

std::vector<double> valeursParDefaut(const std::string &id)
{
    std::vector<double> v;
    if (const Plugin *p = plugin(id))
        for (const Parametre &q : p->parametres)
            for (int i = 0; i < q.dimensions; ++i)
                v.push_back(i < int(q.defaut.size()) ? q.defaut[i] : 0);
    return v;
}

template <class P>
static bool calculer(const std::string &id, P *px, int l, int h, const std::vector<double> &valeurs, double temps)
{
    const Plugin *desc = plugin(id);
    if (!desc || !px || l < 1 || h < 1)
        return false;
    Global &g = global();
    Etat *e = nullptr;
    {
        std::lock_guard v(g.verrou);
        auto &place = g.etats[id];
        if (!place)
            place = std::make_unique<Etat>();
        e = place.get();
        std::lock_guard ve(e->verrou);
        if (!e->effet && !e->pret) {
            e->pret = true; // un seul essai de création
            HE::ImageEffectPlugin *pl = g.cache->getPluginById(id);
            try {
                std::unique_ptr<HE::Instance> inst(pl ? pl->createInstance(kOfxImageEffectContextFilter, nullptr) : nullptr);
                auto *ef = dynamic_cast<Effet *>(inst.get());
                if (ef) {
                    ef->l = l, ef->h = h;
                    const OfxStatus s = ef->createInstanceAction();
                    if (s == kOfxStatOK || s == kOfxStatReplyDefault) {
                        inst.release();
                        e->effet.reset(ef);
                    }
                }
            } catch (...) {
            }
        }
    }
    std::lock_guard ve(e->verrou);
    Effet *ef = e->effet.get();
    if (!ef)
        return false;
    // valeurs des paramètres, dans l'ordre de la description
    size_t k = 0;
    for (const Parametre &p : desc->parametres) {
        std::vector<double> &n = ef->valeurs.nombres[p.nom];
        n.resize(p.dimensions);
        for (int i = 0; i < p.dimensions; ++i, ++k)
            n[i] = k < valeurs.size() ? valeurs[k] : (i < int(p.defaut.size()) ? p.defaut[i] : 0);
    }
    try {
        ef->l = l, ef->h = h;
        ef->temps = temps;
        if constexpr (std::is_same_v<P, float>)
            ef->sourceFine = px;
        else
            ef->source = px;
        if (!ef->getClipPreferences())
            return false;
        auto *sortie = dynamic_cast<Clip *>(ef->getClip(kOfxImageEffectOutputClipName));
        if (!sortie)
            return false;
        if (sortie->sortie) { // taille changée : nouvelle image de sortie
            sortie->sortie->releaseReference();
            sortie->sortie = nullptr;
        }
        const OfxPointD echelle{1, 1};
        const OfxRectI fenetre{0, 0, l, h};
        bool ok = false;
        if (ef->beginRenderAction(temps, temps, 1, false, echelle, true, false) == kOfxStatOK || true) {
            const OfxStatus s = ef->renderAction(temps, kOfxImageFieldNone, fenetre, echelle, true, false, false);
            ef->endRenderAction(temps, temps, 1, false, echelle, true, false);
            ok = s == kOfxStatOK && sortie->sortie;
        }
        if (ok)
            depuisOfx(sortie->sortie->donnees().data(), px, l, h, octetsParCanal(sortie->getPixelDepth()));
        if (sortie->sortie) {
            sortie->sortie->releaseReference();
            sortie->sortie = nullptr;
        }
        ef->source = nullptr;
        ef->sourceFine = nullptr;
        return ok;
    } catch (...) {
        ef->source = nullptr;
        ef->sourceFine = nullptr;
        return false;
    }
}

bool appliquer(const std::string &id, uint8_t *px, int l, int h, const std::vector<double> &valeurs, double temps)
{
    return calculer(id, px, l, h, valeurs, temps);
}

bool appliquer(const std::string &id, float *px, int l, int h, const std::vector<double> &valeurs, double temps)
{
    // beaucoup de plugins coupent tout ce qui dépasse 1 : les lumières HDR leur sont données resserrées, comme dans l'aperçu
    std::vector<float> t(size_t(l) * h * 4);
    image::parLignes(h, size_t(l) * h, [&](int a, int b) {
        for (size_t i = size_t(a) * l * 4; i < size_t(b) * l * 4; ++i)
            t[i] = (i & 3) == 3 ? px[i] / 255 : CourbesHdr::serrer(std::max(0.0f, px[i] / 255));
    });
    if (!calculer(id, t.data(), l, h, valeurs, temps))
        return false;
    image::parLignes(h, size_t(l) * h, [&](int a, int b) {
        for (size_t i = size_t(a) * l * 4; i < size_t(b) * l * 4; i += 4) {
            // couleur plus vive que le BT.709 (composante sous 0, que le plugin ne voit pas) : gardée là où il change peu
            float change = 0;
            for (int k = 0; k < 3; ++k)
                change = std::max(change, std::abs(t[i + k] - CourbesHdr::serrer(std::max(0.0f, px[i + k] / 255))));
            const float garde = std::clamp(1 - 4 * change, 0.0f, 1.0f);
            for (int k = 0; k < 3; ++k)
                px[i + k] = 255 * CourbesHdr::ouvrir(t[i + k]) + std::min(0.0f, px[i + k]) * garde;
            px[i + 3] = 255 * std::clamp(t[i + 3], 0.0f, 1.0f);
        }
    });
    return true;
}

} // namespace ofx

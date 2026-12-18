#include "PresetManager.h"
#include "Parameters.h"

namespace
{
const juce::Identifier presetNameId ("presetName");
const juce::Identifier presetIsUserId ("presetIsUser");

using Values = std::vector<std::pair<juce::String, float>>;

void addBand (Values& v, int band, int type, float freq, float gain = 0.0f, float q = 0.707f)
{
    v.push_back ({ params::bandId (band, "on"), 1.0f });
    v.push_back ({ params::bandId (band, "type"), (float) type });
    v.push_back ({ params::bandId (band, "freq"), freq });
    v.push_back ({ params::bandId (band, "gain"), gain });
    v.push_back ({ params::bandId (band, "q"), q });
}

void addDynamic (Values& v, int band, float thresh, float range, float attack, float release)
{
    v.push_back ({ params::bandId (band, "dyn"), 1.0f });
    v.push_back ({ params::bandId (band, "thresh"), thresh });
    v.push_back ({ params::bandId (band, "range"), range });
    v.push_back ({ params::bandId (band, "attack"), attack });
    v.push_back ({ params::bandId (band, "release"), release });
}

void addAir (Values& v, float freq, float drive, float tone, float mix, int character)
{
    v.push_back ({ params::airOn, 1.0f });
    v.push_back ({ params::airFreq, freq });
    v.push_back ({ params::airDrive, drive });
    v.push_back ({ params::airTone, tone });
    v.push_back ({ params::airMix, mix });
    v.push_back ({ params::airChar, (float) character });
}
} // namespace

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state)
    : apvts (state), directory (defaultDirectory())
{
    for (auto* p : apvts.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
            parameters.add (r);

    using namespace params;
    factory.push_back ({ "Default", {} });

    { Values v; addBand (v, 2, Bell, 6500.0f, 0.0f, 3.0f); addDynamic (v, 2, -30.0f, -8.0f, 1.0f, 80.0f);
      factory.push_back ({ "De-esser", v }); }

    { Values v; addBand (v, 0, LowCut, 90.0f); v.push_back ({ bandId (0, "slope"), 1.0f });
      addBand (v, 1, Bell, 300.0f, -2.5f, 1.4f); addDynamic (v, 1, -28.0f, -4.0f, 10.0f, 150.0f);
      addBand (v, 3, Bell, 3000.0f, 2.0f, 1.0f);
      addAir (v, 9000.0f, 6.0f, 0.0f, 35.0f, Tape);
      factory.push_back ({ "Vocal Clarity", v }); }

    { Values v; addBand (v, 1, LowShelf, 80.0f, 2.0f); addBand (v, 2, Bell, 400.0f, -2.0f, 1.2f);
      addAir (v, 7000.0f, 9.0f, 0.2f, 40.0f, Tape);
      factory.push_back ({ "Drum Bus Air", v }); }

    { Values v; addBand (v, 0, LowCut, 25.0f); v.push_back ({ bandId (0, "slope"), 2.0f });
      addBand (v, 1, LowShelf, 60.0f, 1.0f); addBand (v, 5, HighShelf, 12000.0f, 1.5f);
      addAir (v, 10000.0f, 4.0f, 0.0f, 25.0f, Soft);
      factory.push_back ({ "Mix Bus Sweetener", v }); }

    { Values v; addBand (v, 1, Bell, 60.0f, 3.0f, 1.2f); addBand (v, 2, Bell, 350.0f, -4.0f, 2.0f);
      addBand (v, 3, Bell, 4000.0f, 2.0f, 1.5f);
      factory.push_back ({ "Kick Tight", v }); }

    { Values v; addBand (v, 0, LowCut, 120.0f); v.push_back ({ bandId (0, "slope"), 1.0f });
      addBand (v, 3, Bell, 2500.0f, -3.0f, 2.0f); addDynamic (v, 3, -32.0f, -5.0f, 5.0f, 120.0f);
      addAir (v, 6000.0f, 8.0f, -0.3f, 45.0f, Tube);
      factory.push_back ({ "Acoustic Guitar", v }); }

    markClean();
}

juce::File PresetManager::defaultDirectory()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory)
        .getChildFile ("Library/Audio/Presets/Bagareal/Air EQ");
   #else
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("Bagareal").getChildFile ("Air EQ").getChildFile ("Presets");
   #endif
}

juce::String PresetManager::sanitiseName (const juce::String& name)
{
    return juce::File::createLegalFileName (name.trim()).substring (0, 64).trim();
}

juce::File PresetManager::fileFor (const juce::String& name) const
{
    return directory.getChildFile (sanitiseName (name) + extension);
}

juce::StringArray PresetManager::getFactoryNames() const
{
    juce::StringArray names;
    for (auto& f : factory)
        names.add (f.name);
    return names;
}

juce::StringArray PresetManager::getUserNames() const
{
    juce::StringArray names;
    for (auto& f : directory.findChildFiles (juce::File::findFiles, false, juce::String ("*") + extension))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

void PresetManager::setParameter (juce::RangedAudioParameter& p, float normalised)
{
    if (std::abs (p.getValue() - normalised) < 1.0e-7f)
        return;
    p.beginChangeGesture();
    p.setValueNotifyingHost (normalised);
    p.endChangeGesture();
}

std::vector<float> PresetManager::captureValues() const
{
    std::vector<float> v;
    v.reserve ((size_t) parameters.size());
    for (auto* p : parameters)
        v.push_back (p->getValue());
    return v;
}

void PresetManager::applyValues (const std::vector<float>& values)
{
    for (int i = 0; i < parameters.size() && i < (int) values.size(); ++i)
        setParameter (*parameters[i], values[(size_t) i]);
}

void PresetManager::setCurrent (const juce::String& name, bool isUser)
{
    apvts.state.setProperty (presetNameId, name, nullptr);
    apvts.state.setProperty (presetIsUserId, isUser, nullptr);
    markClean();
}

juce::String PresetManager::getCurrentName() const
{
    return apvts.state.getProperty (presetNameId, "Default").toString();
}

bool PresetManager::isCurrentUserPreset() const
{
    return (bool) apvts.state.getProperty (presetIsUserId, false);
}

void PresetManager::markClean()
{
    cleanValues = captureValues();
}

bool PresetManager::isDirty() const
{
    const auto now = captureValues();
    for (size_t i = 0; i < now.size() && i < cleanValues.size(); ++i)
        if (std::abs (now[i] - cleanValues[i]) > 1.0e-5f)
            return true;
    return false;
}

void PresetManager::resetParameters (const juce::StringArray& ids)
{
    for (auto& id : ids)
        if (auto* p = apvts.getParameter (id))
            setParameter (*p, p->getDefaultValue());
}

void PresetManager::resetAll()
{
    for (auto* p : parameters)
        setParameter (*p, p->getDefaultValue());
    setCurrent ("Default", false);
}

void PresetManager::loadFactory (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) factory.size()))
        return;

    // Start from defaults so values of other presets do not leak in.
    std::vector<float> values;
    for (auto* p : parameters)
        values.push_back (p->getDefaultValue());

    for (auto& [id, real] : factory[(size_t) index].values)
        for (int i = 0; i < parameters.size(); ++i)
            if (parameters[i]->getParameterID() == id)
                values[(size_t) i] = parameters[i]->convertTo0to1 (real);

    applyValues (values);
    setCurrent (factory[(size_t) index].name, false);
}

bool PresetManager::loadUser (const juce::String& name)
{
    const auto xml = juce::XmlDocument::parse (fileFor (name));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;

    const auto tree = juce::ValueTree::fromXml (*xml);
    std::vector<float> values;
    for (auto* p : parameters)
    {
        float v = p->getDefaultValue();
        const auto child = tree.getChildWithProperty ("id", p->getParameterID());
        if (child.isValid() && child.hasProperty ("value"))
            v = p->convertTo0to1 ((float) child.getProperty ("value"));
        values.push_back (v);
    }

    applyValues (values);
    setCurrent (fileFor (name).getFileNameWithoutExtension(), true);
    return true;
}

bool PresetManager::saveUser (const juce::String& name)
{
    const auto clean = sanitiseName (name);
    if (clean.isEmpty() || ! directory.createDirectory())
        return false;

    auto state = apvts.copyState();
    state.setProperty (presetNameId, clean, nullptr);
    state.setProperty (presetIsUserId, true, nullptr);
    const auto xml = state.createXml();
    if (xml == nullptr || ! xml->writeTo (fileFor (clean)))
        return false;

    setCurrent (clean, true);
    return true;
}

bool PresetManager::deleteUser (const juce::String& name)
{
    if (! fileFor (name).deleteFile())
        return false;
    if (isCurrentUserPreset() && getCurrentName() == name)
        apvts.state.setProperty (presetIsUserId, false, nullptr);
    return true;
}

bool PresetManager::renameUser (const juce::String& oldName, const juce::String& newName)
{
    const auto clean = sanitiseName (newName);
    if (clean.isEmpty() || fileFor (clean).exists())
        return false;
    if (! fileFor (oldName).moveFileTo (fileFor (clean)))
        return false;
    if (isCurrentUserPreset() && getCurrentName() == oldName)
        apvts.state.setProperty (presetNameId, clean, nullptr);
    return true;
}

void PresetManager::loadNext (int direction)
{
    const auto factoryNames = getFactoryNames();
    const auto userNames = getUserNames();
    const int total = factoryNames.size() + userNames.size();
    if (total == 0)
        return;

    int current = isCurrentUserPreset() ? factoryNames.size() + userNames.indexOf (getCurrentName())
                                        : factoryNames.indexOf (getCurrentName());
    if (current < 0)
        current = direction > 0 ? -1 : 0;

    const int next = ((current + direction) % total + total) % total;
    if (next < factoryNames.size())
        loadFactory (next);
    else
        loadUser (userNames[next - factoryNames.size()]);
}

//==============================================================================
// Backup and restore. Bank file layout:
//   <AirEQBank format="1"><Preset name="My Vocal"><{state tag} .../></Preset> ...</AirEQBank>
namespace
{
const char* const bankTag = "AirEQBank";

// Returns the (name, state element) pairs of a bank file or of a single preset file.
std::vector<std::pair<juce::String, std::unique_ptr<juce::XmlElement>>>
    readPresets (const juce::File& file, const juce::String& stateTag)
{
    std::vector<std::pair<juce::String, std::unique_ptr<juce::XmlElement>>> out;
    const auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr)
        return out;

    if (xml->hasTagName (bankTag))
    {
        for (auto* preset : xml->getChildWithTagNameIterator ("Preset"))
        {
            const auto name = PresetManager::sanitiseName (preset->getStringAttribute ("name"));
            auto* state = preset->getFirstChildElement();
            if (name.isNotEmpty() && state != nullptr && state->hasTagName (stateTag))
                out.emplace_back (name, std::make_unique<juce::XmlElement> (*state));
        }
    }
    else if (xml->hasTagName (stateTag))
    {
        const auto name = PresetManager::sanitiseName (file.getFileNameWithoutExtension());
        if (name.isNotEmpty())
            out.emplace_back (name, std::make_unique<juce::XmlElement> (*xml));
    }
    return out;
}
} // namespace

int PresetManager::exportBank (const juce::File& file) const
{
    juce::XmlElement bank (bankTag);
    bank.setAttribute ("format", 1);

    int count = 0;
    for (auto& name : getUserNames())
    {
        const auto xml = juce::XmlDocument::parse (fileFor (name));
        if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
            continue;

        auto* preset = bank.createNewChildElement ("Preset");
        preset->setAttribute ("name", name);
        preset->addChildElement (new juce::XmlElement (*xml));
        ++count;
    }

    if (count == 0 || ! file.getParentDirectory().createDirectory() || ! bank.writeTo (file))
        return -1;
    return count;
}

juce::StringArray PresetManager::readBankNames (const juce::File& file) const
{
    juce::StringArray names;
    for (auto& entry : readPresets (file, apvts.state.getType().toString()))
        names.add (entry.first);
    return names;
}

PresetManager::ImportResult PresetManager::importBank (const juce::File& file, ImportMode mode)
{
    ImportResult result;
    if (! directory.createDirectory())
        return result;

    for (auto& [name, state] : readPresets (file, apvts.state.getType().toString()))
    {
        auto target = name;
        const bool exists = fileFor (target).existsAsFile();

        if (exists && mode == ImportMode::skipExisting)
        {
            ++result.skipped;
            continue;
        }

        if (exists && mode == ImportMode::keepBoth)
        {
            for (int n = 2; fileFor (target).existsAsFile(); ++n)
                target = name + " (" + juce::String (n) + ")";
        }

        if (state->writeTo (fileFor (target)))
        {
            if (exists && mode == ImportMode::replace) ++result.replaced;
            else ++result.added;
        }
    }
    return result;
}

//==============================================================================
PresetManager::Slot PresetManager::snapshotNow() const
{
    Slot s;
    s.used = true;
    s.values = captureValues();
    s.clean = cleanValues;
    s.name = getCurrentName();
    s.isUser = isCurrentUserPreset();
    return s;
}

void PresetManager::switchAB()
{
    slots[activeSlot] = snapshotNow();
    activeSlot = 1 - activeSlot;

    if (! slots[activeSlot].used)
        return; // first visit to this slot: it starts as a copy of what is loaded now

    const auto target = slots[activeSlot];
    applyValues (target.values);
    apvts.state.setProperty (presetNameId, target.name, nullptr);
    apvts.state.setProperty (presetIsUserId, target.isUser, nullptr);
    cleanValues = target.clean;
}

void PresetManager::copyToOtherSlot()
{
    slots[activeSlot] = snapshotNow();
    slots[1 - activeSlot] = slots[activeSlot];
}

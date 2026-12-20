#include "PresetManager.h"
#include "Parameters.h"

namespace
{
const juce::Identifier presetNameId ("presetName");
const juce::Identifier presetIsUserId ("presetIsUser");

using Values = std::vector<std::pair<juce::String, float>>;
} // namespace

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state)
    : apvts (state), directory (defaultDirectory())
{
    for (auto* p : apvts.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
            parameters.add (r);

    using namespace params;
    factory.push_back ({ "Default", {} });

    factory.push_back ({ "Lead Vocal",         { { pattern, (float) Cardioid }, { input, 0.0f },  { voicing, 1.0f }, { proximity, 0.15f }, { tube, 1.0f }, { output, 0.0f } } });
    factory.push_back ({ "Close and Intimate", { { pattern, (float) Cardioid }, { input, 3.0f },  { voicing, 1.0f }, { proximity, 0.55f }, { tube, 1.0f }, { output, 0.0f } } });
    factory.push_back ({ "Loud Belt",          { { pattern, (float) Cardioid }, { input, 12.0f }, { voicing, 1.0f }, { proximity, 0.10f }, { tube, 1.0f }, { output, -3.0f } } });
    factory.push_back ({ "Omni Room",          { { pattern, (float) Omni },     { input, 0.0f },  { voicing, 1.0f }, { proximity, 0.0f },  { tube, 1.0f }, { output, 0.0f } } });
    factory.push_back ({ "Gentle Colour",      { { pattern, (float) Cardioid }, { input, 0.0f },  { voicing, 0.5f }, { proximity, 0.0f },  { tube, 1.0f }, { output, 0.0f } } });
    factory.push_back ({ "Tube Only",          { { pattern, (float) Cardioid }, { input, 9.0f },  { voicing, 0.0f }, { proximity, 0.0f },  { tube, 1.0f }, { output, -2.0f } } });
    factory.push_back ({ "Worn Tube",          { { pattern, (float) Cardioid }, { input, 10.0f }, { voicing, 1.0f }, { proximity, 0.20f }, { tube, 0.65f }, { output, -3.0f } } });

    markClean();
}

juce::File PresetManager::defaultDirectory()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory)
        .getChildFile ("Library/Audio/Presets/Bagareal/Tony C-800 G");
   #else
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("Bagareal").getChildFile ("Tony C-800 G").getChildFile ("Presets");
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
//   <TonyC800GBank format="1"><Preset name="My Vocal"><{state tag} .../></Preset> ...</TonyC800GBank>
namespace
{
const char* const bankTag = "TonyC800GBank";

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

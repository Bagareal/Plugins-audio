#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Factory presets (built into the plugin) and user presets (one file per preset).
// User preset folder:
//   macOS:          ~/Library/Audio/Presets/Bagareal/Tony C-800 G
//   Windows, Linux: <Documents>/Bagareal/Tony C-800 G/Presets
class PresetManager
{
public:
    static constexpr const char* extension = ".tonyc800gpreset";

    explicit PresetManager (juce::AudioProcessorValueTreeState&);

    static juce::File defaultDirectory();
    void setDirectory (const juce::File& dir) { directory = dir; } // used by the tests
    juce::File getDirectory() const { return directory; }

    juce::StringArray getFactoryNames() const;
    juce::StringArray getUserNames() const;

    void loadFactory (int index);
    bool loadUser (const juce::String& name);
    bool saveUser (const juce::String& name);
    bool deleteUser (const juce::String& name);
    bool renameUser (const juce::String& oldName, const juce::String& newName);
    void resetAll();                       // every parameter back to its default
    void resetParameters (const juce::StringArray& ids);
    void loadNext (int direction);         // +1 next, -1 previous, across factory and user presets

    juce::String getCurrentName() const;
    bool isCurrentUserPreset() const;
    bool isDirty() const;                  // changed since the last load/save
    void markClean();                      // after a state restore from the host

    // Normalised values of all parameters, used for dirty checks and undo.
    std::vector<float> captureValues() const;
    void applyValues (const std::vector<float>& values);

    // A/B compare: two complete plug-in states (parameters + preset name). Kept while the plug-in
    // instance lives; switching never creates an undo step.
    int getActiveSlot() const noexcept { return activeSlot; }   // 0 = A, 1 = B
    void switchAB();
    void copyToOtherSlot();                                      // current state -> the slot that is not active

    static juce::String sanitiseName (const juce::String& name);

    // Backup: all user presets in one file (extension below). A single .tonyc800gpreset file
    // can be imported too.
    static constexpr const char* bankExtension = ".tonyc800gbank";
    enum class ImportMode { replace, keepBoth, skipExisting };
    struct ImportResult { int added = 0, replaced = 0, skipped = 0; };

    int exportBank (const juce::File& file) const;                  // number of presets written, -1 on error
    juce::StringArray readBankNames (const juce::File& file) const; // empty if not a valid file
    ImportResult importBank (const juce::File& file, ImportMode mode);

private:
    struct Factory
    {
        juce::String name;
        std::vector<std::pair<juce::String, float>> values; // parameter id, real value
    };

    void setCurrent (const juce::String& name, bool isUser);
    void setParameter (juce::RangedAudioParameter&, float normalised);
    juce::File fileFor (const juce::String& name) const;

    juce::AudioProcessorValueTreeState& apvts;
    juce::Array<juce::RangedAudioParameter*> parameters;
    std::vector<Factory> factory;
    juce::File directory;
    std::vector<float> cleanValues;

    struct Slot { bool used = false; std::vector<float> values, clean; juce::String name; bool isUser = false; };
    Slot slots[2];
    int activeSlot = 0;
    Slot snapshotNow() const;
};

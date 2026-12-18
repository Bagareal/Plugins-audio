#include "PresetBar.h"

//==============================================================================
IconButton::IconButton (const juce::String& label, Icon i, bool isPrimary)
    : juce::Button (label), icon (i), primary (isPrimary)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

static juce::Path iconPath (IconButton::Icon icon, juce::Rectangle<float> r)
{
    juce::Path p;
    const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
    switch (icon)
    {
        case IconButton::Icon::left:
            p.startNewSubPath (x + w * 0.65f, y + h * 0.15f); p.lineTo (x + w * 0.3f, y + h * 0.5f); p.lineTo (x + w * 0.65f, y + h * 0.85f);
            break;
        case IconButton::Icon::right:
            p.startNewSubPath (x + w * 0.35f, y + h * 0.15f); p.lineTo (x + w * 0.7f, y + h * 0.5f); p.lineTo (x + w * 0.35f, y + h * 0.85f);
            break;
        case IconButton::Icon::save:
            p.startNewSubPath (x, y); p.lineTo (x + w * 0.75f, y); p.lineTo (x + w, y + h * 0.25f); p.lineTo (x + w, y + h); p.lineTo (x, y + h); p.closeSubPath();
            p.startNewSubPath (x + w * 0.25f, y); p.lineTo (x + w * 0.25f, y + h * 0.3f); p.lineTo (x + w * 0.65f, y + h * 0.3f); p.lineTo (x + w * 0.65f, y);
            p.startNewSubPath (x + w * 0.25f, y + h); p.lineTo (x + w * 0.25f, y + h * 0.6f); p.lineTo (x + w * 0.75f, y + h * 0.6f); p.lineTo (x + w * 0.75f, y + h);
            break;
        case IconButton::Icon::reset:
        {
            // Counter-clockwise arrow: arc from 12 o'clock round to about 10 o'clock,
            // arrow head at 12 o'clock pointing left.
            const auto c = r.getCentre();
            const float rad = w * 0.42f;
            p.addCentredArc (c.x, c.y, rad, rad, 0.0f, 0.0f, juce::MathConstants<float>::twoPi - 1.1f, true);
            const juce::Point<float> top (c.x, c.y - rad);
            const float a = w * 0.26f;
            p.startNewSubPath (top.x + a, top.y - a);
            p.lineTo (top);
            p.lineTo (top.x + a, top.y + a);
            break;
        }
        case IconButton::Icon::none:
        default: break;
    }
    return p;
}

void IconButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto area = getLocalBounds().toFloat().reduced (0.5f);
    const auto fill = primary ? (highlighted ? theme::accent.brighter (0.15f) : theme::accent)
                              : (highlighted ? theme::panelEdge : theme::panel);
    g.setColour (down ? fill.darker (0.15f) : fill);
    g.fillRoundedRectangle (area, 6.0f);
    if (! primary)
    {
        g.setColour (theme::panelEdge);
        g.drawRoundedRectangle (area, 6.0f, 1.0f);
    }

    const auto fg = primary ? theme::background : (getButtonText().isEmpty() ? theme::textDim : theme::text);
    auto content = getLocalBounds().reduced (10, 0);

    if (icon != Icon::none)
    {
        const float s = 13.0f;
        juce::Rectangle<float> iconArea;
        if (getButtonText().isEmpty())
            iconArea = juce::Rectangle<float> (s, s).withCentre (getLocalBounds().toFloat().getCentre());
        else
        {
            iconArea = juce::Rectangle<float> ((float) content.getX(), (float) getHeight() * 0.5f - s * 0.5f, s, s);
            content.removeFromLeft ((int) s + 6);
        }
        g.setColour (fg);
        g.strokePath (iconPath (icon, iconArea), juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    if (getButtonText().isEmpty())
        return;

    if (icon == Icon::none) // preset name: text, "modified" mark, drop-down arrow
    {
        auto name = getButtonText();
        const bool dirty = name.endsWith (" *");
        if (dirty) name = name.dropLastCharacters (2);

        g.setFont (theme::font (12.5f));
        g.setColour (theme::text);
        const int textW = std::min (content.getWidth() - 30, (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name) + 1);
        g.drawText (name, content.withWidth (textW), juce::Justification::centredLeft, true);
        if (dirty)
        {
            g.setColour (theme::accent);
            g.drawText ("*", content.withTrimmedLeft (textW + 4).withWidth (12), juce::Justification::centredLeft);
        }

        juce::Path arrow;
        const float ax = (float) content.getRight() - 4.0f, ay = (float) getHeight() * 0.5f;
        arrow.startNewSubPath (ax - 4.0f, ay - 2.0f); arrow.lineTo (ax, ay + 2.0f); arrow.lineTo (ax + 4.0f, ay - 2.0f);
        g.setColour (theme::textDim);
        g.strokePath (arrow, juce::PathStrokeType (1.5f));
        return;
    }

    g.setColour (fg);
    g.setFont (theme::font (12.0f, primary));
    g.drawText (getButtonText(), content, juce::Justification::centredLeft);
}

//==============================================================================
PresetBar::PresetBar (AirEqAudioProcessor& p, std::function<void()> before)
    : processor (p), presets (p.presets), beforeChange (std::move (before))
{
    for (auto* b : { &prevButton, &nameButton, &nextButton, &saveButton, &resetButton })
        addAndMakeVisible (b);

    prevButton.setTooltip ("Previous preset");
    nextButton.setTooltip ("Next preset");
    saveButton.setTooltip ("Save the current settings as a preset");
    resetButton.setTooltip ("Reset everything to default");

    prevButton.onClick = [this] { beforeChange(); presets.loadNext (-1); refresh(); };
    nextButton.onClick = [this] { beforeChange(); presets.loadNext (1); refresh(); };
    nameButton.onClick = [this] { showMenu(); };
    saveButton.onClick = [this] { save(); };
    resetButton.onClick = [this] { confirmReset(); };

    refresh();
}

void PresetBar::refresh()
{
    const auto name = presets.getCurrentName();
    const bool dirty = presets.isDirty();
    if (name == shownName && dirty == shownDirty)
        return;
    shownName = name;
    shownDirty = dirty;
    nameButton.setButtonText (name + (dirty ? " *" : ""));
    nameButton.setTooltip (dirty ? "Modified, not saved" : juce::String());
    nameButton.repaint();
}

void PresetBar::paint (juce::Graphics&) {}

void PresetBar::resized()
{
    auto r = getLocalBounds();
    prevButton.setBounds (r.removeFromLeft (30));
    r.removeFromLeft (6);
    nameButton.setBounds (r.removeFromLeft (240));
    r.removeFromLeft (6);
    nextButton.setBounds (r.removeFromLeft (30));
    r.removeFromLeft (12);
    saveButton.setBounds (r.removeFromLeft (80));
    r.removeFromLeft (6);
    resetButton.setBounds (r.removeFromLeft (86));
}

void PresetBar::showMenu()
{
    juce::PopupMenu menu;
    const auto current = presets.getCurrentName();
    const bool isUser = presets.isCurrentUserPreset();

    const auto factoryNames = presets.getFactoryNames();
    const auto userNames = presets.getUserNames();

    menu.addSectionHeader ("FACTORY");
    for (int i = 0; i < factoryNames.size(); ++i)
        menu.addItem (1 + i, factoryNames[i], true, ! isUser && factoryNames[i] == current);

    menu.addSectionHeader ("USER");
    if (userNames.isEmpty())
        menu.addItem (-1, "No user presets yet", false);
    for (int i = 0; i < userNames.size(); ++i)
        menu.addItem (1000 + i, userNames[i], true, isUser && userNames[i] == current);

    menu.addSeparator();
    menu.addItem (2001, "Save as...");
    menu.addItem (2002, "Rename...", isUser);
    menu.addItem (2003, isUser ? "Delete \"" + current + "\"" : juce::String ("Delete"), isUser);
    menu.addItem (2004, "Open preset folder");
    menu.addSeparator();
    menu.addItem (2005, "Export all my presets (backup)...", ! userNames.isEmpty());
    menu.addItem (2006, "Import presets...");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&nameButton).withMinimumWidth (nameButton.getWidth()),
                        [this, factoryNames, userNames] (int result)
                        {
                            if (result <= 0) return;
                            if (result < 1000) { beforeChange(); presets.loadFactory (result - 1); }
                            else if (result < 2000) { beforeChange(); presets.loadUser (userNames[result - 1000]); }
                            else if (result == 2001) saveAs (presets.getCurrentName());
                            else if (result == 2002) renameCurrent();
                            else if (result == 2003) deleteCurrent();
                            else if (result == 2004)
                            {
                                presets.getDirectory().createDirectory();
                                presets.getDirectory().startAsProcess();
                            }
                            else if (result == 2005) exportPresets();
                            else if (result == 2006) importPresets();
                            refresh();
                        });
}

void PresetBar::save()
{
    // Own presets are overwritten, factory presets ask for a new name.
    if (presets.isCurrentUserPreset())
    {
        presets.saveUser (presets.getCurrentName());
        refresh();
    }
    else
        saveAs (presets.getCurrentName() == "Default" ? juce::String() : presets.getCurrentName() + " copy");
}

void PresetBar::askForName (const juce::String& title, const juce::String& initial, std::function<void (juce::String)> onOk)
{
    auto* top = getTopLevelComponent();
    auto* w = new juce::AlertWindow (title, {}, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", initial, "Name");
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    top->addAndMakeVisible (w);
    w->setCentrePosition (top->getLocalBounds().getCentre());
    if (auto* editor = w->getTextEditor ("name"))
        editor->grabKeyboardFocus();

    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, onOk] (int result)
    {
        if (result == 1)
            onOk (w->getTextEditorContents ("name"));
    }), true);
}

static void confirm (juce::Component& owner, const juce::String& message, const juce::String& okText, std::function<void()> onOk)
{
    auto* top = owner.getTopLevelComponent();
    auto* w = new juce::AlertWindow ({}, message, juce::MessageBoxIconType::NoIcon);
    w->addButton (okText, 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    top->addAndMakeVisible (w);
    w->setCentrePosition (top->getLocalBounds().getCentre());
    w->enterModalState (true, juce::ModalCallbackFunction::create ([onOk] (int result)
    {
        if (result == 1)
            onOk();
    }), true);
}

static void notice (juce::Component& owner, const juce::String& message)
{
    auto* top = owner.getTopLevelComponent();
    auto* w = new juce::AlertWindow ({}, message, juce::MessageBoxIconType::NoIcon);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    top->addAndMakeVisible (w);
    w->setCentrePosition (top->getLocalBounds().getCentre());
    w->enterModalState (true, nullptr, true);
}

void PresetBar::saveAs (const juce::String& suggestedName)
{
    juce::Component::SafePointer<PresetBar> safe (this);
    askForName ("Save preset", suggestedName, [safe] (juce::String name)
    {
        if (safe == nullptr) return;
        name = PresetManager::sanitiseName (name);
        if (name.isEmpty()) return;

        auto doSave = [safe, name]
        {
            if (safe == nullptr) return;
            safe->presets.saveUser (name);
            safe->refresh();
        };

        if (safe->presets.getUserNames().contains (name))
            confirm (*safe, "A preset called \"" + name + "\" already exists. Replace it?", "Replace", doSave);
        else
            doSave();
    });
}

void PresetBar::renameCurrent()
{
    juce::Component::SafePointer<PresetBar> safe (this);
    const auto oldName = presets.getCurrentName();
    askForName ("Rename preset", oldName, [safe, oldName] (juce::String name)
    {
        if (safe == nullptr) return;
        safe->presets.renameUser (oldName, name);
        safe->shownName = {};
        safe->refresh();
    });
}

void PresetBar::deleteCurrent()
{
    juce::Component::SafePointer<PresetBar> safe (this);
    const auto name = presets.getCurrentName();
    confirm (*this, "Delete the preset \"" + name + "\"? This cannot be undone.", "Delete", [safe, name]
    {
        if (safe == nullptr) return;
        safe->presets.deleteUser (name);
        safe->shownName = {};
        safe->refresh();
    });
}

void PresetBar::confirmReset()
{
    juce::Component::SafePointer<PresetBar> safe (this);
    confirm (*this, "Reset all bands and knobs to default?", "Reset", [safe]
    {
        if (safe == nullptr) return;
        safe->beforeChange();
        safe->presets.resetAll();
        safe->refresh();
    });
}

//==============================================================================
void PresetBar::exportPresets()
{
    const auto suggested = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                               .getChildFile (juce::String ("Air EQ presets ")
                                              + juce::Time::getCurrentTime().formatted ("%Y-%m-%d")
                                              + PresetManager::bankExtension);

    chooser = std::make_unique<juce::FileChooser> ("Export all my presets", suggested, juce::String ("*") + PresetManager::bankExtension);
    juce::Component::SafePointer<PresetBar> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr || fc.getResult() == juce::File())
                                  return;
                              const auto file = fc.getResult().withFileExtension (PresetManager::bankExtension);
                              const int count = safe->presets.exportBank (file);
                              notice (*safe, count < 0 ? juce::String ("The presets could not be exported.")
                                                       : "Exported " + juce::String (count) + (count == 1 ? " preset" : " presets")
                                                             + " to:\n" + file.getFullPathName());
                          });
}

void PresetBar::importPresets()
{
    const auto start = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser> ("Import presets", start,
                                                   juce::String ("*") + PresetManager::bankExtension + ";*" + PresetManager::extension);
    juce::Component::SafePointer<PresetBar> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr || fc.getResult() == juce::File())
                                  return;
                              const auto file = fc.getResult();
                              const auto names = safe->presets.readBankNames (file);
                              if (names.isEmpty())
                              {
                                  notice (*safe, "This file does not contain any Air EQ presets.");
                                  return;
                              }
                              safe->askImportMode (file, names);
                          });
}

void PresetBar::askImportMode (const juce::File& file, const juce::StringArray& names)
{
    const auto existing = presets.getUserNames();
    int clashes = 0;
    for (auto& n : names)
        if (existing.contains (n))
            ++clashes;

    if (clashes == 0)
    {
        runImport (file, PresetManager::ImportMode::keepBoth);
        return;
    }

    auto* top = getTopLevelComponent();
    auto* w = new juce::AlertWindow ({}, juce::String (clashes) + (clashes == 1 ? " preset in this file has" : " presets in this file have")
                                              + " the same name as one you already have. What should happen to "
                                              + (clashes == 1 ? "it?" : "them?"),
                                     juce::MessageBoxIconType::NoIcon);
    w->addButton ("Replace", 1);
    w->addButton ("Keep both", 2, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Skip them", 3);
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    top->addAndMakeVisible (w);
    w->setCentrePosition (top->getLocalBounds().getCentre());

    juce::Component::SafePointer<PresetBar> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, file] (int result)
    {
        if (safe == nullptr || result == 0)
            return;
        safe->runImport (file, result == 1 ? PresetManager::ImportMode::replace
                                           : result == 2 ? PresetManager::ImportMode::keepBoth
                                                         : PresetManager::ImportMode::skipExisting);
    }), true);
}

void PresetBar::runImport (const juce::File& file, PresetManager::ImportMode mode)
{
    const auto r = presets.importBank (file, mode);
    juce::String msg = "Imported " + juce::String (r.added + r.replaced) + (r.added + r.replaced == 1 ? " preset" : " presets");
    if (r.replaced > 0) msg << " (" << r.replaced << " replaced)";
    if (r.skipped > 0) msg << ", " << r.skipped << " skipped";
    notice (*this, msg + ".");
}

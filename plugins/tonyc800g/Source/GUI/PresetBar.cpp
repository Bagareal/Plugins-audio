#include "PresetBar.h"
#include "Dialog.h"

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
            // Open circle, about 3/4 of a turn; the arrow head is filled (see iconHead).
            const auto c = r.getCentre();
            const float rad = w * 0.36f;
            p.addCentredArc (c.x, c.y, rad, rad, 0.0f, -0.55f, 4.15f, true);
            break;
        }
        case IconButton::Icon::undo:
        case IconButton::Icon::redo:
        {
            const auto c = r.getCentre();
            const float rad = w * 0.36f;
            p.addCentredArc (c.x, c.y + h * 0.04f, rad, rad, 0.0f, -0.9f, 2.5f, true);
            if (icon == IconButton::Icon::redo)
                p.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f, c.x, c.y));
            break;
        }
        case IconButton::Icon::none:
        case IconButton::Icon::label:
        default: break;
    }
    return p;
}

// Filled arrow head of the reset icon: at the start of the arc (angle -0.55 rad from 12 o'clock),
// pointing counter-clockwise along the circle.
static juce::Path iconHead (IconButton::Icon icon, juce::Rectangle<float> r)
{
    juce::Path head;
    if (icon != IconButton::Icon::reset && icon != IconButton::Icon::undo && icon != IconButton::Icon::redo)
        return head;

    const bool curl = icon != IconButton::Icon::reset;
    auto c = r.getCentre();
    if (curl) c.y += r.getHeight() * 0.04f;
    const float rad = r.getWidth() * 0.36f, a = curl ? -0.9f : -0.55f;
    const juce::Point<float> pos (c.x + rad * std::sin (a), c.y - rad * std::cos (a));
    const juce::Point<float> along (-std::cos (a), -std::sin (a)); // counter-clockwise tangent
    const juce::Point<float> out (std::sin (a), -std::cos (a));    // radial, away from the centre
    const float len = r.getWidth() * 0.34f, half = r.getWidth() * 0.24f;
    head.addTriangle (pos + along * len, pos + out * half, pos - out * half);
    if (icon == IconButton::Icon::redo)
        head.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f, r.getCentreX(), r.getCentreY()));
    return head;
}

void IconButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto area = getLocalBounds().toFloat().reduced (0.5f);

    if (icon == Icon::none && getButtonText().isNotEmpty()) // preset name: amber LCD
    {
        theme::drawInset (g, area, 4.0f, highlighted ? theme::lcdBg.brighter (0.08f) : theme::lcdBg);
        g.setColour (theme::lcdEdge);
        g.drawRoundedRectangle (area, 4.0f, 1.0f);
        auto content = getLocalBounds().reduced (10, 0);
        auto name = getButtonText();
        const bool dirty = name.endsWith (" *");
        if (dirty) name = name.dropLastCharacters (2);
        g.setFont (theme::mono (13.0f));
        g.setColour (theme::lcdText);
        const int textW = std::min (content.getWidth() - 30, (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name) + 1);
        g.drawText (name, content.withWidth (textW), juce::Justification::centredLeft, true);
        if (dirty)
            g.drawText ("*", content.withTrimmedLeft (textW + 4).withWidth (12), juce::Justification::centredLeft);
        juce::Path arrow;
        const float ax = (float) content.getRight() - 4.0f, ay = (float) getHeight() * 0.5f;
        arrow.startNewSubPath (ax - 4.0f, ay - 2.0f); arrow.lineTo (ax, ay + 2.0f); arrow.lineTo (ax + 4.0f, ay - 2.0f);
        g.setColour (theme::lcdText.withAlpha (0.7f));
        g.strokePath (arrow, juce::PathStrokeType (1.5f));
        return;
    }
    const auto fill = primary ? (highlighted ? theme::accent.brighter (0.15f) : theme::accent)
                              : (highlighted ? theme::panelEdge : theme::panel);
    g.setColour (down ? fill.darker (0.15f) : fill);
    g.fillRoundedRectangle (area, 6.0f);
    if (! primary)
    {
        g.setColour (theme::panelEdge);
        g.drawRoundedRectangle (area, 6.0f, 1.0f);
    }

    auto fg = primary ? theme::background : (getButtonText().isEmpty() ? theme::textDim : theme::text);
    if (! isEnabled())
        fg = fg.withAlpha (0.3f);
    auto content = getLocalBounds().reduced (10, 0);

    if (icon == Icon::label && activeLetter >= 0) // "A/B" with the active letter highlighted
    {
        g.setFont (theme::font (13.0f, true));
        const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), "A/B");
        const float aw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), "A");
        const float slashW = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), "/");
        float x = ((float) getWidth() - tw) * 0.5f;
        const int h = getHeight();
        g.setColour (activeLetter == 0 ? theme::accent : theme::textDim);
        g.drawText ("A", juce::Rectangle<float> (x, 0.0f, aw + 2.0f, (float) h), juce::Justification::centredLeft);
        g.setColour (theme::textDim);
        g.drawText ("/", juce::Rectangle<float> (x + aw, 0.0f, slashW + 2.0f, (float) h), juce::Justification::centredLeft);
        g.setColour (activeLetter == 1 ? theme::accent : theme::textDim);
        g.drawText ("B", juce::Rectangle<float> (x + aw + slashW, 0.0f, tw, (float) h), juce::Justification::centredLeft);
        return;
    }

    if (icon == Icon::label) // plain centred text (dialog buttons)
    {
        g.setColour (fg);
        g.setFont (theme::font (12.5f, primary));
        g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred);
        return;
    }

    if (icon != Icon::none)
    {
        const float s = icon == Icon::reset ? 17.0f : 13.0f;
        juce::Rectangle<float> iconArea;
        if (getButtonText().isEmpty())
            iconArea = juce::Rectangle<float> (s, s).withCentre (getLocalBounds().toFloat().getCentre());
        else
        {
            iconArea = juce::Rectangle<float> ((float) content.getX(), (float) getHeight() * 0.5f - s * 0.5f, s, s);
            content.removeFromLeft ((int) s + 6);
        }
        g.setColour (fg);
        g.strokePath (iconPath (icon, iconArea), juce::PathStrokeType (icon == Icon::reset ? 1.8f : 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillPath (iconHead (icon, iconArea));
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
PresetBar::PresetBar (TonyProcessor& p, std::function<void()> before)
    : processor (p), presets (p.presets), beforeChange (std::move (before))
{
    for (auto* b : { &undoButton, &redoButton, &abButton, &copyButton, &prevButton, &nameButton, &nextButton, &saveButton, &resetButton })
        addAndMakeVisible (b);

    prevButton.setTooltip ("Previous preset");
    nextButton.setTooltip ("Next preset");
    saveButton.setTooltip ("Save the current settings as a preset");
    resetButton.setTooltip ("Reset everything to default");

    undoButton.setTooltip ("Undo (Cmd/Ctrl+Z)");
    redoButton.setTooltip ("Redo (Cmd/Ctrl+Shift+Z)");
    abButton.setTooltip ("The A/B button switches between two plug-in states: A and B. Using this, you can quickly compare "
                         "between two different states of the plug-in without having to save a preset.");
    copyButton.setTooltip ("Copy the current state to the other slot (A to B or B to A)");

    undoButton.onClick = [this] { if (processor.undo() && afterStateJump) afterStateJump(); };
    redoButton.onClick = [this] { if (processor.redo() && afterStateJump) afterStateJump(); };
    abButton.onClick = [this]
    {
        presets.switchAB();
        if (afterStateJump) afterStateJump();
    };
    copyButton.onClick = [this] { presets.copyToOtherSlot(); refresh(); };

    prevButton.onClick = [this] { beforeChange(); presets.loadNext (-1); refresh(); };
    nextButton.onClick = [this] { beforeChange(); presets.loadNext (1); refresh(); };
    nameButton.onClick = [this] { showMenu(); };
    saveButton.onClick = [this] { save(); };
    resetButton.onClick = [this] { confirmReset(); };

    refresh();
}

void PresetBar::refresh()
{
    undoButton.setEnabled (processor.canUndo());
    redoButton.setEnabled (processor.canRedo());
    abButton.setActiveLetter (presets.getActiveSlot());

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
    undoButton.setBounds (r.removeFromLeft (30));
    r.removeFromLeft (4);
    redoButton.setBounds (r.removeFromLeft (30));
    r.removeFromLeft (10);
    abButton.setBounds (r.removeFromLeft (46));
    r.removeFromLeft (4);
    copyButton.setBounds (r.removeFromLeft (54));
    r.removeFromLeft (12);
    prevButton.setBounds (r.removeFromLeft (30));
    r.removeFromLeft (6);
    nameButton.setBounds (r.removeFromLeft (170));
    r.removeFromLeft (6);
    nextButton.setBounds (r.removeFromLeft (30));
    r.removeFromLeft (12);
    saveButton.setBounds (r.removeFromLeft (70));
    r.removeFromLeft (6);
    resetButton.setBounds (r.removeFromLeft (76));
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
    if (auto* d = Dialog::find (*this))
        d->show (title, {}, { { "Cancel", 0 }, { "Save", 1, true } },
                 [onOk] (int result, const juce::String& text) { if (result == 1) onOk (text); }, initial, true);
}

static void confirm (juce::Component& owner, const juce::String& message, const juce::String& okText, std::function<void()> onOk)
{
    if (auto* d = Dialog::find (owner))
        d->show ({}, message, { { "Cancel", 0 }, { okText, 1, true } },
                 [onOk] (int result, const juce::String&) { if (result == 1) onOk(); });
}

static void notice (juce::Component& owner, const juce::String& message)
{
    if (auto* d = Dialog::find (owner))
        d->show ({}, message, { { "OK", 1, true } });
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
                               .getChildFile (juce::String ("Tony C-800 G presets ")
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
                                                             + " to \"" + file.getFileName() + "\" in the folder \"" + file.getParentDirectory().getFileName() + "\".");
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
                                  notice (*safe, "This file does not contain any Tony C-800 G presets.");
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

    auto* d = Dialog::find (*this);
    if (d == nullptr)
        return;

    juce::Component::SafePointer<PresetBar> safe (this);
    d->show ({}, juce::String (clashes) + (clashes == 1 ? " preset in this file has" : " presets in this file have")
                     + " the same name as one you already have. What should happen to " + (clashes == 1 ? "it?" : "them?"),
             { { "Cancel", 0 }, { "Skip them", 3 }, { "Keep both", 2, true }, { "Replace", 1 } },
             [safe, file] (int result, const juce::String&)
             {
                 if (safe == nullptr || result == 0)
                     return;
                 safe->runImport (file, result == 1 ? PresetManager::ImportMode::replace
                                                    : result == 2 ? PresetManager::ImportMode::keepBoth
                                                                  : PresetManager::ImportMode::skipExisting);
             });
}

void PresetBar::runImport (const juce::File& file, PresetManager::ImportMode mode)
{
    const auto r = presets.importBank (file, mode);
    juce::String msg = "Imported " + juce::String (r.added + r.replaced) + (r.added + r.replaced == 1 ? " preset" : " presets");
    if (r.replaced > 0) msg << " (" << r.replaced << " replaced)";
    if (r.skipped > 0) msg << ", " << r.skipped << " skipped";
    notice (*this, msg + ".");
}

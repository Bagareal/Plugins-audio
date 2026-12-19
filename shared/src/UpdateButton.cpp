#include "UpdateButton.h"
#include "Dialog.h"

UpdateButton::UpdateButton()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    updateTooltip();
    if (updater::networkSupported() && updater::autoCheckEnabled())
        runCheck (false);
}

void UpdateButton::updateTooltip()
{
    switch (state)
    {
        case State::available:   setTooltip ("Version " + latest.version + " is available. Click to update."); break;
        case State::downloading: setTooltip ("Downloading the installer..."); break;
        case State::idle:        setTooltip ("Installed version. Click for update options."); break;
    }
}

void UpdateButton::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat().reduced (0.5f);
    const bool green = state != State::idle;

    if (green)
    {
        g.setColour (state == State::downloading ? theme::dynamic.withAlpha (0.28f)
                                                 : (hover ? theme::dynamic.brighter (0.15f) : theme::dynamic));
        g.fillRoundedRectangle (area, 6.0f);
        if (state == State::downloading)
        {
            g.setColour (theme::dynamic);
            g.fillRoundedRectangle (area.withWidth (area.getWidth() * juce::jlimit (0.0f, 1.0f, fraction)), 6.0f);
        }
    }
    else
    {
        g.setColour (hover ? theme::panelEdge : theme::panel);
        g.fillRoundedRectangle (area, 6.0f);
        g.setColour (theme::panelEdge);
        g.drawRoundedRectangle (area, 6.0f, 1.0f);
    }

    juce::String text = "v" + updater::currentVersion();
    if (state == State::available)        text = "Update to " + latest.version;
    else if (state == State::downloading) text = "Downloading " + juce::String (juce::roundToInt (fraction * 100.0f)) + "%";

    const auto fg = green ? theme::background : theme::textDim;
    auto content = getLocalBounds();

    if (state == State::available)
    {
        // small "download" arrow
        const float cx = 17.0f, cy = (float) getHeight() * 0.5f;
        juce::Path arrow;
        arrow.startNewSubPath (cx, cy - 6.0f); arrow.lineTo (cx, cy + 4.0f);
        arrow.startNewSubPath (cx - 4.5f, cy); arrow.lineTo (cx, cy + 4.5f); arrow.lineTo (cx + 4.5f, cy);
        arrow.startNewSubPath (cx - 6.0f, cy + 8.0f); arrow.lineTo (cx + 6.0f, cy + 8.0f);
        g.setColour (fg);
        g.strokePath (arrow, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        content.removeFromLeft (28);
    }

    g.setColour (state == State::downloading ? theme::text : fg);
    g.setFont (theme::font (12.0f, state == State::available));
    g.drawText (text, content, state == State::available ? juce::Justification::centredLeft : juce::Justification::centred);
}

void UpdateButton::mouseUp (const juce::MouseEvent& e)
{
    if (! contains (e.getPosition()) || e.mouseWasDraggedSinceMouseDown())
        return;

    if (state == State::available)
        showUpdateDialog();
    else if (state == State::idle)
        showMenu();
}

void UpdateButton::showMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader (juce::String (BAGAREAL_PLUGIN_NAME) + " " + updater::currentVersion());
    menu.addItem (1, updater::networkSupported() ? "Check for updates now" : "Open the releases page to check for updates");
    if (updater::networkSupported())
    {
        menu.addItem (2, "Check automatically when the window opens", true, updater::autoCheckEnabled());
        menu.addItem (3, "Open the releases page");
    }

    juce::Component::SafePointer<UpdateButton> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [safe] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;
                            if (result == 1 && updater::networkSupported())
                                safe->runCheck (true);
                            else if (result == 2)
                                updater::setAutoCheckEnabled (! updater::autoCheckEnabled());
                            else
                                juce::URL (updater::releasesPage).launchInDefaultBrowser();
                        });
}

void UpdateButton::runCheck (bool manual)
{
    juce::Component::SafePointer<UpdateButton> safe (this);
    checker.check (manual, [safe, manual] (bool ok, updater::Release release)
    {
        if (safe != nullptr)
            safe->onCheckResult (manual, ok, release);
    });
}

void UpdateButton::onCheckResult (bool manual, bool ok, const updater::Release& release)
{
    if (state == State::downloading)
        return;

    const bool newer = ok && updater::isNewer (release.version, updater::currentVersion());
    if (newer)
    {
        latest = release;
        state = State::available;
    }
    else
        state = State::idle;
    updateTooltip();
    repaint();

    if (! manual)
        return;

    auto* dialog = Dialog::find (*this);
    if (dialog == nullptr)
        return;

    if (newer)
        showUpdateDialog();
    else if (ok)
        dialog->show ({}, "You have the latest version (" + updater::currentVersion() + ").", { { "OK", 1, true } });
    else
        dialog->show ({}, "Could not reach GitHub to check for updates. You can look for the latest version on the releases page.",
                      { { "Close", 0 }, { "Open releases page", 1, true } },
                      [] (int result, const juce::String&)
                      {
                          if (result == 1)
                              juce::URL (updater::releasesPage).launchInDefaultBrowser();
                      });
}

void UpdateButton::showUpdateDialog()
{
    auto* dialog = Dialog::find (*this);
    if (dialog == nullptr)
        return;

    const bool direct = updater::canInstallDirectly() && latest.assetUrl.isNotEmpty();
    auto message = juce::String (BAGAREAL_PLUGIN_NAME) + " " + latest.version + " is available. You are using " + updater::currentVersion() + ".";
    if (direct)
        message << "\n\nThe installer is downloaded to your Downloads folder and opened. Quit your DAW before installing, then open it again.";
    else
        message << "\n\nOpen the releases page to download it.";

    std::vector<Dialog::Choice> choices { { "Later", 0 } };
    if (direct)
        choices.push_back ({ "Release page", 2 });
    choices.push_back ({ direct ? "Download and install" : "Open releases page", 1, true });

    juce::Component::SafePointer<UpdateButton> safe (this);
    dialog->show ("Update available", message, std::move (choices), [safe, direct] (int result, const juce::String&)
    {
        if (safe == nullptr || result == 0)
            return;
        if (result == 1 && direct)
            safe->startDownload();
        else
            juce::URL (safe->latest.pageUrl.isNotEmpty() ? safe->latest.pageUrl : juce::String (updater::releasesPage)).launchInDefaultBrowser();
    });
}

void UpdateButton::startDownload()
{
    state = State::downloading;
    fraction = 0.0f;
    updateTooltip();
    repaint();

    juce::Component::SafePointer<UpdateButton> safe (this);
    downloader.start (latest,
        [safe] (float f)
        {
            if (safe == nullptr) return;
            safe->fraction = f;
            safe->repaint();
        },
        [safe] (updater::Downloader::Result result)
        {
            if (safe == nullptr) return;
            safe->state = State::available;
            safe->updateTooltip();
            safe->repaint();

            auto* dialog = Dialog::find (*safe);
            if (dialog == nullptr)
                return;

            if (result.ok)
            {
                const bool opened = result.file.startAsProcess();
                dialog->show ("Download complete",
                              opened ? "The installer \"" + result.file.getFileName() + "\" was saved in your Downloads folder and opened.\n\n"
                                         "Quit your DAW before running it, then open the DAW again."
                                     : "The installer \"" + result.file.getFileName() + "\" was saved in your Downloads folder, but it could not be opened "
                                         "automatically. Open it from there, after quitting your DAW.",
                              { { "OK", 1, true } });
            }
            else
                dialog->show ("Download failed", result.error + " You can download it from the releases page.",
                              { { "Close", 0 }, { "Open releases page", 1, true } },
                              [] (int r, const juce::String&)
                              {
                                  if (r == 1)
                                      juce::URL (updater::releasesPage).launchInDefaultBrowser();
                              });
        });
}

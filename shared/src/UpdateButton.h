#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Updater.h"
#include "GUI/Theme.h"   // provided by each plugin: namespace theme { background, panel, panelEdge, text, textDim, dynamic, font() }

// Shows the installed version (grey). When GitHub has a newer release it turns green
// ("Update to x.y.z"); a click then downloads the installer for this system and opens it.
class UpdateButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int preferredWidth = 132;

    UpdateButton();

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }

    // Called with the result of a check (also used by the tests to preview the "update available" look).
    void onCheckResult (bool manual, bool ok, const updater::Release&);

private:
    enum class State { idle, available, downloading };

    void runCheck (bool manual);
    void showMenu();
    void showUpdateDialog();
    void startDownload();
    void updateTooltip();

    updater::Checker checker;
    updater::Downloader downloader;
    updater::Release latest;
    State state = State::idle;
    float fraction = 0.0f;
    bool hover = false;
};

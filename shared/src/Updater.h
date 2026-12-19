#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

// Set by the plugin's CMake (bagareal_plugin_common): BAGAREAL_PLUGIN_ID, BAGAREAL_PLUGIN_NAME and
// BAGAREAL_PLUGIN_VERSION come from plugins/<id>/plugin.json.
#ifndef BAGAREAL_PLUGIN_ID
 #define BAGAREAL_PLUGIN_ID "plugin"
#endif
#ifndef BAGAREAL_PLUGIN_NAME
 #define BAGAREAL_PLUGIN_NAME "Plugin"
#endif
#ifndef BAGAREAL_PLUGIN_VERSION
 #define BAGAREAL_PLUGIN_VERSION "0.0.0"
#endif

// Checks GitHub for a newer release of this plugin and downloads its installer.
// All plug-ins live in one repository; the releases of this plug-in have the tag "<id>-v<version>".
// The only data sent is the normal HTTP request (your IP address and "<id>/<version>" as user agent).
namespace updater
{
inline const char* repository = "Bagareal/Plugins-audio";
inline const char* releasesPage = "https://github.com/Bagareal/Plugins-audio/releases";

struct Release
{
    bool valid = false;
    juce::String version;    // "0.3.1" (no leading v)
    juce::String pageUrl;    // release page
    juce::String assetName;  // installer for this system, empty if there is none
    juce::String assetUrl;
    juce::String sha256;     // lower case hex, empty if GitHub did not provide it
};

juce::String currentVersion();
int compareVersions (const juce::String& a, const juce::String& b);  // <0, 0, >0
bool isNewer (const juce::String& candidate, const juce::String& current);

// End of the installer file name for this system: "macos.pkg", "windows-setup.exe", "linux-x64.tar.gz".
juce::String platformSuffix();
// 'json' is the list of releases of the repository. The newest release (highest version) whose tag starts
// with 'tagPrefix' ("aireq-v") is returned; releases of other plug-ins and the installer release are ignored.
Release parseLatestRelease (const juce::String& json, const juce::String& tagPrefix, const juce::String& suffix);
juce::String tagPrefix();   // "<id>-v"
bool isTrustedDownloadUrl (const juce::String& url);

bool networkSupported();   // false on Linux builds (no libcurl): the button then opens the releases page
bool canInstallDirectly(); // true when the downloaded file is an installer that can be opened (macOS, Windows)
bool autoCheckEnabled();
void setAutoCheckEnabled (bool);

// Background check. The callback runs on the message thread.
class Checker : private juce::Thread
{
public:
    using Callback = std::function<void (bool ok, Release release)>;

    Checker();
    ~Checker() override;

    // Results are cached for a few hours unless 'force' is set.
    void check (bool force, Callback callback);

private:
    void run() override;

    juce::CriticalSection lock;
    Callback pending;
    juce::WebInputStream* current = nullptr;
};

// Downloads the installer to the Downloads folder and checks its SHA-256.
class Downloader : private juce::URL::DownloadTaskListener
{
public:
    struct Result { bool ok = false; juce::File file; juce::String error; };

    Downloader();
    ~Downloader() override;

    bool isRunning() const { return task != nullptr; }
    void start (const Release& release, std::function<void (float)> onProgress, std::function<void (Result)> onDone);

private:
    void finished (juce::URL::DownloadTask*, bool success) override;
    void progress (juce::URL::DownloadTask*, juce::int64 done, juce::int64 total) override;

    std::unique_ptr<juce::URL::DownloadTask> task;
    std::shared_ptr<std::atomic<bool>> alive;
    Release release;
    juce::File target;
    std::function<void (float)> progressCallback;
    std::function<void (Result)> doneCallback;
};
} // namespace updater

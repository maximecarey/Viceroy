#pragma once

#include <string>
#include <vector>
#include <array>
#include <functional>
#include <memory>
#include <mutex>
#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <colonize/Coldig.h>
#include <colonize/SoundId.h>
#include <colonize/Gsound.h>
#include <colonize/MusicId.h>
#include "managers/MusicScheduler.h"

namespace Viceroy {

class ClientConfig;
class GameState;

// Alias for convenience
using MusicTrack = Colonize::MusicId;

/**
 * Callback for external music generation or streaming.
 * Generates floating point stereo frames in range [-1.0, 1.0].
 */
using MusicStreamCallback = std::function<void(float* outputStereo, size_t frameCount)>;

/**
 * SoundManager handles audio device initialization, multi-voice mixing
 * of digitized sound effects from COLDIG.BIN, and portable MIDI music
 * playback extracted from GSOUND.COL using SDL2_mixer.
 */
class SoundManager {
public:
    static constexpr size_t MAX_VOICES = 16;
    static constexpr int DEFAULT_SAMPLE_RATE = 44100;

    SoundManager();
    ~SoundManager();

    // Non-copyable
    SoundManager(const SoundManager&) = delete;
    SoundManager& operator=(const SoundManager&) = delete;

    /**
     * Initialize audio device and SDL_mixer without loading assets.
     * @return True if audio device opened successfully.
     */
    bool initialize();

    /**
     * Initialize audio device and load sound effects (COLDIG.BIN) and music (GSOUND.COL).
     * @param assetsPath Directory containing game assets.
     * @return True if initialized.
     */
    bool initialize(const std::string& assetsPath);

    /**
     * Load an arbitrary GSOUND.COL soundtrack file.
     */
    bool loadGsound(const std::string& filepath);

    /**
     * Shut down audio device and free resources.
     */
    void shutdown();

    /**
     * Returns true if audio device and sound data are successfully initialized.
     */
    bool isInitialized() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return _initialized; }

    // ========================================================================
    // Sound Effects Playback
    // ========================================================================

    /**
     * Play a sound effect by its typed SoundId.
     * Multiple sounds can play simultaneously through SDL_mixer.
     * @param id The sound identifier.
     * @param volume Relative volume multiplier [0.0f .. 1.0f].
     */
    void playSound(Colonize::SoundId id, float volume = 1.0f);

    /**
     * Stop all active instances of a specific sound effect.
     */
    void stopSound(Colonize::SoundId id);

    /**
     * Stop all currently playing sound effect voices.
     */
    void stopAllSounds();

    /**
     * Check if a specific sound is currently playing.
     */
    bool isSoundPlaying(Colonize::SoundId id) const;

    // ========================================================================
    // Music Playback
    // ========================================================================

    /**
     * Start playing a background music track or cutscene theme.
     * @param id The music track identifier from GSOUND.COL.
     * @param loop If true, music loops when finished.
     */
    void playMusic(Colonize::MusicId id, bool loop = true);

    /**
     * Play a raw Standard MIDI buffer directly.
     * @param midiBuffer SMF format 0 or 1 byte vector.
     * @param loop If true, music loops when finished.
     * @param bpm Approximate tempo in beats per minute for position calculation.
     */
    void playMidi(const std::vector<uint8_t>& midiBuffer, bool loop = true, uint8_t bpm = 120);

    /**
     * Zero out MIDI CC 91 (Reverb Depth) across all MTrk chunks in an SMF buffer
     * so tracks play dry without synthesizer echo/reverb.
     */
    static void disableMidiReverbInBuffer(std::vector<uint8_t>& midiBuffer);

    /**
     * Stop background music playback.
     */
    void stopMusic();

    /**
     * Pause music playback without resetting position.
     */
    void pauseMusic();

    /**
     * Resume paused music playback.
     */
    void resumeMusic();

    /**
     * Query music playback status.
     */
    bool isMusicPlaying() const;
    bool isMusicPaused() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return _musicPaused; }
    Colonize::MusicId getCurrentMusicTrack() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return _currentMusicId; }
    Colonize::MusicId getCurrentMusicId() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return _currentMusicId; }

    /**
     * Query current music playback position in ticks (72 ticks per beat).
     */
    uint32_t getMusicPositionTicks() const;

    /**
     * Register a callback to stream audio directly into the music channel.
     */
    void setMusicStreamCallback(MusicStreamCallback callback);

    // ========================================================================
    // Volume & Mute Controls
    // ========================================================================

    void setMasterVolume(float volume);
    float getMasterVolume() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return _masterVolume; }

    void setSfxVolume(float volume);
    float getSfxVolume() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return _sfxVolume; }

    void setMusicVolume(float volume);
    float getMusicVolume() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return _musicVolume; }

    void setSfxMuted(bool muted);
    bool isSfxMuted() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return _sfxMuted; }

    void setMusicMuted(bool muted);
    bool isMusicMuted() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return _musicMuted; }

    // Story 12.3: SoundOptions sync & contextual music scheduler
    void setBackgroundMusicEnabled(bool enabled);
    bool isBackgroundMusicEnabled() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return _backgroundMusicEnabled; }

    void setEventMusicEnabled(bool enabled);
    bool isEventMusicEnabled() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return _eventMusicEnabled; }

    void setSoundEffectsEnabled(bool enabled) { setSfxMuted(!enabled); }
    bool isSoundEffectsEnabled() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return !_sfxMuted; }

    void setMusicEchoEnabled(bool enabled);
    bool isMusicEchoEnabled() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return _musicEchoEnabled; }

    void syncFromGameState(const GameState& state);
    void syncFromClientConfig(const ClientConfig& config);

    void playEventMusic(Colonize::MusicId id);
    void playManualTrack(Colonize::MusicId id);
    void clearManualTrackOverride();
    void updateMusicScheduler(MusicContext context);
    MusicScheduler& getMusicScheduler() { return _scheduler; }
    const MusicScheduler& getMusicScheduler() const { return _scheduler; }

    /**
     * Set an optional custom SoundFont (.sf2) file path for MIDI synthesis.
     */
    bool setSoundFont(const std::string& path);
    std::string getSoundFont() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return _soundFontPath; }
    std::string getDefaultSoundFont() const { std::lock_guard<std::recursive_mutex> lock(_musicMutex); return _defaultSoundFontPath; }

    /**
     * Access underlying Coldig instance.
     */
    const Colonize::Coldig& getColdig() const { return _coldig; }

    /**
     * Access underlying Gsound instance.
     */
    const Colonize::Gsound& getGsound() const { return _gsound; }

private:
    void playMusicLocked(Colonize::MusicId id, bool loop, bool startPaused);
    void playMidiLocked(const std::vector<uint8_t>& midiBuffer, bool loop, uint8_t bpm, bool startPaused);
    void applyVolumes();
    void restartCurrentMusicPreservingState();

    mutable std::recursive_mutex _musicMutex;

    std::string _defaultSoundFontPath;
    std::string _soundFontPath;
    Colonize::Coldig _coldig;
    Colonize::Gsound _gsound;
    bool _initialized = false;

    // SDL_mixer sound effects chunks
    std::vector<Mix_Chunk*> _sfxChunks;
    std::vector<std::vector<uint8_t>> _sfxWavBuffers;
    std::array<Colonize::SoundId, MAX_VOICES> _channelSounds{};
    std::array<bool, MAX_VOICES> _channelActive{};

    // SDL_mixer music
    Mix_Music* _currentMixMusic = nullptr;
    std::vector<uint8_t> _currentMidiBuffer;

    // Volume settings
    float _masterVolume = 1.0f;
    float _sfxVolume = 0.8f;
    float _musicVolume = 0.7f;
    bool _sfxMuted = false;
    bool _musicMuted = false;
    bool _backgroundMusicEnabled = true;
    bool _eventMusicEnabled = true;
    bool _musicEchoEnabled = true;
    bool _playingEventMusic = false;
    MusicContext _currentContext = MusicContext::Colonial;
    MusicScheduler _scheduler;

    // Music state
    Colonize::MusicId _currentMusicId = Colonize::MusicId::None;
    bool _musicPlaying = false;
    bool _musicPaused = false;
    bool _musicLoop = true;
    MusicStreamCallback _musicStreamCallback;

    // Timing for visualizer / position query
    Uint32 _playbackStartTime = 0;
    Uint32 _pauseStartTime = 0;
    Uint32 _totalPausedMs = 0;
    uint8_t _currentBpm = 120;

    // Platform-native fallback handles (e.g. macOS AudioToolbox when SDL_mixer lacks sf2)
    void* _nativePlayer = nullptr;
    void* _nativeSequence = nullptr;
    double _nativeTrackLength = 0.0;
};

} // namespace Viceroy

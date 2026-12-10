#include "SoundManager.h"
#include "game/ClientConfig.h"
#include "game/GameState.h"
#include <iostream>
#include <filesystem>
#include <cmath>
#include <algorithm>

#ifdef __APPLE__
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#endif

namespace Viceroy {

SoundManager::SoundManager() = default;

SoundManager::~SoundManager() {
    shutdown();
}

bool SoundManager::initialize() {
    if (_initialized) {
        return true;
    }

    // 1. Ensure SDL audio subsystem is initialized
    if ((SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) == 0) {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
            std::cerr << "[SoundManager] Failed to init SDL audio subsystem: " 
                      << SDL_GetError() << std::endl;
            return false;
        }
    }

    // 2. Initialize SDL_mixer with MIDI support
    Mix_Init(MIX_INIT_MID);
    if (Mix_OpenAudio(DEFAULT_SAMPLE_RATE, MIX_DEFAULT_FORMAT, 2, 2048) < 0) {
        std::cerr << "[SoundManager] Failed to open SDL_mixer audio: " 
                  << Mix_GetError() << std::endl;
        Mix_Quit();
        return false;
    }

    Mix_AllocateChannels(MAX_VOICES);
    applyVolumes();

    _initialized = true;
    return true;
}

bool SoundManager::initialize(const std::string& assetsPath) {
    if (!initialize()) {
        return false;
    }

    // 3. Load COLDIG.BIN sound effects archive
    std::string coldigFile = assetsPath + "/COLDIG.BIN";
    if (!std::filesystem::exists(coldigFile)) {
        coldigFile = assetsPath + "/coldig.bin";
    }

    if (std::filesystem::exists(coldigFile)) {
        try {
            if (_coldig.load(coldigFile)) {
                std::cout << "[SoundManager] Loaded " << _coldig.soundCount() 
                          << " sound effects from " << coldigFile << std::endl;

                // Pre-convert sound effects into SDL_mixer Mix_Chunk instances
                for (Mix_Chunk* oldChunk : _sfxChunks) {
                    if (oldChunk) {
                        Mix_FreeChunk(oldChunk);
                    }
                }
                _sfxChunks.clear();
                _sfxWavBuffers.clear();
                _sfxChunks.reserve(_coldig.soundCount());
                _sfxWavBuffers.reserve(_coldig.soundCount());

                for (size_t i = 0; i < _coldig.soundCount(); ++i) {
                    const auto& sfx = _coldig.getSound(i);
                    auto header = Colonize::Coldig::createWavHeader(static_cast<uint32_t>(sfx.pcmData.size()), sfx.sampleRate);
                    std::vector<uint8_t> wavData = std::move(header);
                    wavData.insert(wavData.end(), sfx.pcmData.begin(), sfx.pcmData.end());

                    _sfxWavBuffers.push_back(std::move(wavData));
                    SDL_RWops* rw = SDL_RWFromConstMem(_sfxWavBuffers.back().data(), static_cast<int>(_sfxWavBuffers.back().size()));
                    Mix_Chunk* chunk = Mix_LoadWAV_RW(rw, 1);
                    _sfxChunks.push_back(chunk);
                }
            }
        } catch (const std::exception& e) {
            std::cerr << "[SoundManager] Failed to load COLDIG: " << e.what() << std::endl;
        }
    }

    // 4. Load GSOUND.COL music soundtrack archive
    std::string gsoundFile = assetsPath + "/GSOUND.COL";
    if (!std::filesystem::exists(gsoundFile)) {
        gsoundFile = assetsPath + "/gsound.col";
    }

    if (std::filesystem::exists(gsoundFile)) {
        loadGsound(gsoundFile);
    }

    // 5. Check for optional SoundFont override (VICEROY_SOUNDFONT env or assets/soundfont.sf2)
    _defaultSoundFontPath.clear();
    std::error_code ec;
    const char* envSf2 = std::getenv("VICEROY_SOUNDFONT");
    if (envSf2 && std::filesystem::is_regular_file(envSf2, ec) && !ec) {
        _defaultSoundFontPath = envSf2;
        setSoundFont(envSf2);
    } else {
        ec.clear();
        std::string assetSf2 = assetsPath + "/soundfont.sf2";
        if (std::filesystem::is_regular_file(assetSf2, ec) && !ec) {
            _defaultSoundFontPath = assetSf2;
            setSoundFont(assetSf2);
        }
    }

    applyVolumes();
    return true;
}

bool SoundManager::loadGsound(const std::string& filepath) {
    try {
        if (_gsound.load(filepath)) {
            std::cout << "[SoundManager] Loaded " << _gsound.getTrackCount() 
                      << " music tracks from " << filepath << std::endl;
            return true;
        }
    } catch (const std::exception& e) {
        std::cerr << "[SoundManager] Failed to load GSOUND: " << e.what() << std::endl;
    }
    return false;
}

void SoundManager::shutdown() {
    if (!_initialized) {
        return;
    }

    stopMusic();
    stopAllSounds();

    for (auto* chunk : _sfxChunks) {
        if (chunk) {
            Mix_FreeChunk(chunk);
        }
    }
    _sfxChunks.clear();
    _sfxWavBuffers.clear();

    Mix_CloseAudio();
    Mix_Quit();

    _initialized = false;
}

void SoundManager::playSound(Colonize::SoundId id, float volume) {
    if (!_initialized || _sfxMuted) {
        return;
    }

    size_t idx = static_cast<size_t>(id);
    if (idx < _sfxChunks.size() && _sfxChunks[idx] != nullptr) {
        int vol = static_cast<int>(std::clamp(volume, 0.0f, 1.0f) * (_masterVolume * _sfxVolume) * MIX_MAX_VOLUME);
        Mix_VolumeChunk(_sfxChunks[idx], vol);
        int channel = Mix_PlayChannel(-1, _sfxChunks[idx], 0);
        if (channel >= 0 && channel < static_cast<int>(MAX_VOICES)) {
            _channelSounds[static_cast<size_t>(channel)] = id;
            _channelActive[static_cast<size_t>(channel)] = true;
        }
    }
}

void SoundManager::stopSound(Colonize::SoundId id) {
    if (!_initialized) {
        return;
    }
    for (size_t ch = 0; ch < MAX_VOICES; ++ch) {
        if (_channelActive[ch] && _channelSounds[ch] == id) {
            Mix_HaltChannel(static_cast<int>(ch));
            _channelActive[ch] = false;
        }
    }
}

void SoundManager::stopAllSounds() {
    if (!_initialized) {
        return;
    }
    Mix_HaltChannel(-1);
    for (size_t ch = 0; ch < MAX_VOICES; ++ch) {
        _channelActive[ch] = false;
    }
}

bool SoundManager::isSoundPlaying(Colonize::SoundId id) const {
    for (size_t ch = 0; ch < MAX_VOICES; ++ch) {
        if (_channelActive[ch] && _channelSounds[ch] == id) {
            if (Mix_Playing(static_cast<int>(ch)) > 0) {
                return true;
            }
        }
    }
    return false;
}

void SoundManager::playMusic(Colonize::MusicId id, bool loop) {
    if (id == Colonize::MusicId::None || !_gsound.isLoaded()) {
        stopMusic();
        return;
    }

    auto midi = _gsound.createStandardMidi(id);
    auto info = _gsound.getTrackVisualInfo(id);
    playMidi(midi, loop, info.tempoBpm > 0 ? info.tempoBpm : 51);
    _currentMusicId = id;
}

void SoundManager::playMidi(const std::vector<uint8_t>& midiBuffer, bool loop, uint8_t bpm) {
    stopMusic();

    if (midiBuffer.empty()) {
        return;
    }

    _musicLoop = loop;
    _musicPlaying = true;
    _musicPaused = _musicMuted;
    _currentBpm = bpm > 0 ? bpm : 51;
    _playbackStartTime = SDL_GetTicks();
    _totalPausedMs = 0;
    _pauseStartTime = _musicMuted ? _playbackStartTime : 0;

    _currentMidiBuffer = midiBuffer;
    if (!_initialized) {
        return;
    }

    // 1. Try SDL_mixer standard cross-platform MIDI loader first (Linux, Windows)
    SDL_RWops* rw = SDL_RWFromConstMem(_currentMidiBuffer.data(), static_cast<int>(_currentMidiBuffer.size()));
    if (rw) {
        _currentMixMusic = Mix_LoadMUS_RW(rw, 1);
        if (_currentMixMusic) {
            applyVolumes();
            Mix_PlayMusic(_currentMixMusic, loop ? -1 : 1);
            if (_musicMuted) {
                Mix_PauseMusic();
            }
            return;
        }
    }

    // 2. On Apple platforms, fall back seamlessly to native AudioToolbox (built-in Roland GS synth)
#ifdef __APPLE__
    MusicPlayer player = nullptr;
    if (NewMusicPlayer(&player) == noErr) {
        MusicSequence sequence = nullptr;
        if (NewMusicSequence(&sequence) == noErr) {
            CFDataRef cfData = CFDataCreate(kCFAllocatorDefault, _currentMidiBuffer.data(), _currentMidiBuffer.size());
            OSStatus status = MusicSequenceFileLoadData(sequence, cfData, kMusicSequenceFile_MIDIType, 0);
            CFRelease(cfData);

            if (status == noErr) {
                _nativePlayer = player;
                _nativeSequence = sequence;
                MusicPlayerSetSequence(player, sequence);

                UInt32 numTracks = 0;
                MusicSequenceGetTrackCount(sequence, &numTracks);
                MusicTimeStamp maxTrackLen = 0;
                for (UInt32 t = 0; t < numTracks; ++t) {
                    ::MusicTrack track = nullptr;
                    MusicSequenceGetIndTrack(sequence, t, &track);
                    MusicTimeStamp trackLen = 0;
                    UInt32 sz = sizeof(trackLen);
                    MusicTrackGetProperty(track, kSequenceTrackProperty_TrackLength, &trackLen, &sz);
                    if (trackLen > maxTrackLen) {
                        maxTrackLen = trackLen;
                    }
                }
                _nativeTrackLength = static_cast<double>(maxTrackLen);

                if (loop && maxTrackLen > 0) {
                    MusicTrackLoopInfo loopInfo;
                    loopInfo.loopDuration = maxTrackLen;
                    loopInfo.numberOfLoops = 0; // 0 = infinite loop
                    for (UInt32 t = 0; t < numTracks; ++t) {
                        ::MusicTrack track = nullptr;
                        MusicSequenceGetIndTrack(sequence, t, &track);
                        MusicTrackSetProperty(track, kSequenceTrackProperty_LoopInfo, &loopInfo, sizeof(loopInfo));
                    }
                }

                MusicPlayerPreroll(player);
                if (!_musicMuted) {
                    MusicPlayerStart(player);
                }
            } else {
                DisposeMusicSequence(sequence);
                DisposeMusicPlayer(player);
                _musicPlaying = false;
            }
        } else {
            DisposeMusicPlayer(player);
            _musicPlaying = false;
        }
    } else {
        _musicPlaying = false;
    }
#else
    _musicPlaying = false;
#endif
}

void SoundManager::stopMusic() {
    _musicPlaying = false;
    _musicPaused = false;
    _playingEventMusic = false;
    _currentMusicId = Colonize::MusicId::None;
    _nativeTrackLength = 0.0;

    if (_currentMixMusic) {
        Mix_HaltMusic();
        Mix_FreeMusic(_currentMixMusic);
        _currentMixMusic = nullptr;
    }

#ifdef __APPLE__
    if (_nativePlayer) {
        MusicPlayer player = static_cast<MusicPlayer>(_nativePlayer);
        MusicPlayerStop(player);
        DisposeMusicPlayer(player);
        _nativePlayer = nullptr;
    }
    if (_nativeSequence) {
        MusicSequence seq = static_cast<MusicSequence>(_nativeSequence);
        DisposeMusicSequence(seq);
        _nativeSequence = nullptr;
    }
#endif
}

void SoundManager::pauseMusic() {
    if (!_musicPlaying || _musicPaused) return;
    _musicPaused = true;
    _pauseStartTime = SDL_GetTicks();

    if (_currentMixMusic) {
        Mix_PauseMusic();
    }

#ifdef __APPLE__
    if (_nativePlayer) {
        MusicPlayerStop(static_cast<MusicPlayer>(_nativePlayer));
    }
#endif
}

void SoundManager::resumeMusic() {
    if (!_musicPlaying || !_musicPaused) return;
    _musicPaused = false;
    if (_pauseStartTime > 0) {
        _totalPausedMs += (SDL_GetTicks() - _pauseStartTime);
        _pauseStartTime = 0;
    }

    if (_currentMixMusic) {
        Mix_ResumeMusic();
    }

#ifdef __APPLE__
    if (_nativePlayer) {
        MusicPlayerStart(static_cast<MusicPlayer>(_nativePlayer));
    }
#endif
}

bool SoundManager::isMusicPlaying() const {
    if (!_initialized || !_musicPlaying || _musicPaused) {
        return false;
    }
#ifdef __APPLE__
    if (_nativePlayer) {
        Boolean isPlaying = false;
        if (MusicPlayerIsPlaying(static_cast<MusicPlayer>(_nativePlayer), &isPlaying) == noErr) {
            if (isPlaying == 0) {
                return false;
            }
            if (!_musicLoop && _nativeTrackLength > 0.0) {
                MusicTimeStamp curTime = 0;
                if (MusicPlayerGetTime(static_cast<MusicPlayer>(_nativePlayer), &curTime) == noErr &&
                    curTime >= _nativeTrackLength) {
                    return false;
                }
            }
            return true;
        }
    }
#endif
    if (_currentMixMusic) {
        return Mix_PlayingMusic() != 0;
    }
    return _musicPlaying;
}

uint32_t SoundManager::getMusicPositionTicks() const {
#ifdef __APPLE__
    if (_nativePlayer) {
        MusicTimeStamp timeStamp = 0;
        if (MusicPlayerGetTime(static_cast<MusicPlayer>(_nativePlayer), &timeStamp) == noErr) {
            return static_cast<uint32_t>(timeStamp * 72.0);
        }
    }
#endif
    if (!_musicPlaying) return 0;
    Uint32 now = _musicPaused ? _pauseStartTime : SDL_GetTicks();
    Uint32 elapsedMs = (now >= _playbackStartTime + _totalPausedMs) ? (now - _playbackStartTime - _totalPausedMs) : 0;
    return static_cast<uint32_t>((static_cast<uint64_t>(elapsedMs) * _currentBpm * 72) / 60000);
}

void SoundManager::setMusicStreamCallback(MusicStreamCallback callback) {
    _musicStreamCallback = std::move(callback);
}

void SoundManager::applyVolumes() {
    if (!_initialized) {
        return;
    }
    int musicVol = _musicMuted ? 0 : static_cast<int>(_masterVolume * _musicVolume * MIX_MAX_VOLUME);
    Mix_VolumeMusic(musicVol);

    int sfxVol = _sfxMuted ? 0 : static_cast<int>(_masterVolume * _sfxVolume * MIX_MAX_VOLUME);
    Mix_Volume(-1, sfxVol);
}

void SoundManager::setMasterVolume(float volume) {
    _masterVolume = std::clamp(volume, 0.0f, 1.0f);
    applyVolumes();
}

void SoundManager::setSfxVolume(float volume) {
    _sfxVolume = std::clamp(volume, 0.0f, 1.0f);
    applyVolumes();
}

void SoundManager::setMusicVolume(float volume) {
    _musicVolume = std::clamp(volume, 0.0f, 1.0f);
    applyVolumes();
}

void SoundManager::setSfxMuted(bool muted) {
    _sfxMuted = muted;
    if (_sfxMuted) {
        stopAllSounds();
    }
    applyVolumes();
}

void SoundManager::setMusicMuted(bool muted) {
    _musicMuted = muted;
    if (_musicMuted) {
        pauseMusic();
    } else if (_musicPlaying && _musicPaused) {
        resumeMusic();
    }
    applyVolumes();
}

void SoundManager::setBackgroundMusicEnabled(bool enabled) {
    _backgroundMusicEnabled = enabled;
    _musicMuted = (!_backgroundMusicEnabled && !_eventMusicEnabled);
    if (!enabled) {
        _scheduler.setManualOverride(false);
        if (!_playingEventMusic && _musicPlaying) {
            stopMusic();
        }
    }
    applyVolumes();
}

void SoundManager::setEventMusicEnabled(bool enabled) {
    _eventMusicEnabled = enabled;
    _musicMuted = (!_backgroundMusicEnabled && !_eventMusicEnabled);
    if (!enabled && _playingEventMusic) {
        stopMusic();
    }
    applyVolumes();
}

void SoundManager::syncFromGameState(const GameState& state) {
    setBackgroundMusicEnabled(state.isBackgroundMusicEnabled());
    setEventMusicEnabled(state.isEventMusicEnabled());
    setSoundEffectsEnabled(state.isSoundEffectsEnabled());
}

void SoundManager::syncFromClientConfig(const ClientConfig& config) {
    setMasterVolume(static_cast<float>(config.getMasterVolumePercent()) / 100.0f);
    setMusicVolume(static_cast<float>(config.getMusicVolumePercent()) / 100.0f);
    setSfxVolume(static_cast<float>(config.getSfxVolumePercent()) / 100.0f);
    const std::string targetPath =
        (config.isUseCustomSoundFontEnabled() && !config.getSoundFontPath().empty())
            ? config.getSoundFontPath()
            : _defaultSoundFontPath;
    if (targetPath != _soundFontPath) {
        setSoundFont(targetPath);
    }
}

void SoundManager::playEventMusic(Colonize::MusicId id) {
    if (!_eventMusicEnabled || id == Colonize::MusicId::None) {
        return;
    }
    _scheduler.setManualOverride(false);
    _musicMuted = false;
    applyVolumes();
    playMusic(id, false);
    if (_musicPlaying) {
        _playingEventMusic = true;
    }
}

void SoundManager::playManualTrack(Colonize::MusicId id) {
    _scheduler.setManualOverride(true);
    _playingEventMusic = false;
    _musicMuted = false;
    applyVolumes();
    playMusic(id, true);
}

void SoundManager::clearManualTrackOverride() {
    _scheduler.setManualOverride(false);
}

void SoundManager::updateMusicScheduler(MusicContext context) {
    _currentContext = context;
    if (_playingEventMusic) {
        if (!isMusicPlaying()) {
            _playingEventMusic = false;
            if (!_backgroundMusicEnabled) {
                stopMusic();
                return;
            }
        } else {
            return;
        }
    }

    if (!_backgroundMusicEnabled) {
        return;
    }

    if (_scheduler.isManualOverride()) {
        return;
    }

    if (!isMusicPlaying()) {
        const Colonize::MusicId next = _scheduler.selectNextTrack(context);
        if (next != Colonize::MusicId::None) {
            playMusic(next, false);
        }
    }
}

bool SoundManager::setSoundFont(const std::string& path) {
    if (path.empty()) {
        _soundFontPath.clear();
        Mix_SetSoundFonts("");
        if (_musicPlaying && _currentMusicId != Colonize::MusicId::None) {
            playMusic(_currentMusicId, _musicLoop);
        }
        return true;
    }
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec) || ec) {
        return false;
    }
    const int res = Mix_SetSoundFonts(path.c_str());
    if (res == 0) {
        return false;
    }
    _soundFontPath = path;
    std::cout << "[SoundManager] Configured custom SoundFont: " << path << std::endl;
    if (_musicPlaying && _currentMusicId != Colonize::MusicId::None) {
        playMusic(_currentMusicId, _musicLoop);
    }
    return true;
}

} // namespace Viceroy

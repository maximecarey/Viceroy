#include "SoundManager.h"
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

bool SoundManager::initialize(const std::string& assetsPath) {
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
        return false;
    }

    Mix_AllocateChannels(MAX_VOICES);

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
        try {
            if (_gsound.load(gsoundFile)) {
                std::cout << "[SoundManager] Loaded " << _gsound.getTrackCount() 
                          << " music tracks from " << gsoundFile << std::endl;
            }
        } catch (const std::exception& e) {
            std::cerr << "[SoundManager] Failed to load GSOUND: " << e.what() << std::endl;
        }
    }

    // 5. Check for optional SoundFont override (VICEROY_SOUNDFONT env or assets/soundfont.sf2)
    const char* envSf2 = std::getenv("VICEROY_SOUNDFONT");
    if (envSf2 && std::filesystem::exists(envSf2)) {
        setSoundFont(envSf2);
    } else {
        std::string assetSf2 = assetsPath + "/soundfont.sf2";
        if (std::filesystem::exists(assetSf2)) {
            setSoundFont(assetSf2);
        }
    }

    applyVolumes();

    _initialized = true;
    return true;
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
    for (size_t ch = 0; ch < MAX_VOICES; ++ch) {
        if (_channelActive[ch] && _channelSounds[ch] == id) {
            Mix_HaltChannel(static_cast<int>(ch));
            _channelActive[ch] = false;
        }
    }
}

void SoundManager::stopAllSounds() {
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
    stopMusic();

    if (id == Colonize::MusicId::None || !_gsound.isLoaded()) {
        return;
    }

    _currentMusicId = id;
    _musicLoop = loop;
    _musicPlaying = true;
    _musicPaused = false;

    _currentMidiBuffer = _gsound.createStandardMidi(id);
    if (_currentMidiBuffer.empty()) {
        return;
    }

    // 1. Try SDL_mixer standard cross-platform MIDI loader first (Linux, Windows)
    SDL_RWops* rw = SDL_RWFromConstMem(_currentMidiBuffer.data(), static_cast<int>(_currentMidiBuffer.size()));
    if (rw) {
        _currentMixMusic = Mix_LoadMUS_RW(rw, 1);
        if (_currentMixMusic) {
            applyVolumes();
            Mix_PlayMusic(_currentMixMusic, loop ? -1 : 1);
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
                MusicPlayerPreroll(player);
                MusicPlayerStart(player);
            } else {
                DisposeMusicSequence(sequence);
                DisposeMusicPlayer(player);
            }
        } else {
            DisposeMusicPlayer(player);
        }
    }
#endif
}

void SoundManager::stopMusic() {
    _musicPlaying = false;
    _musicPaused = false;
    _currentMusicId = Colonize::MusicId::None;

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

    if (_currentMixMusic) {
        Mix_ResumeMusic();
    }

#ifdef __APPLE__
    if (_nativePlayer) {
        MusicPlayerStart(static_cast<MusicPlayer>(_nativePlayer));
    }
#endif
}

void SoundManager::setMusicStreamCallback(MusicStreamCallback callback) {
    _musicStreamCallback = std::move(callback);
}

void SoundManager::applyVolumes() {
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

bool SoundManager::setSoundFont(const std::string& path) {
    if (path.empty() || !std::filesystem::exists(path)) {
        return false;
    }
    _soundFontPath = path;
    int res = Mix_SetSoundFonts(path.c_str());
    std::cout << "[SoundManager] Configured custom SoundFont: " << path << std::endl;
    return res != 0;
}

} // namespace Viceroy

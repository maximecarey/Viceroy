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
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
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
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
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

    // 5. Check for optional SoundFont override (VICEROY_SOUNDFONT env or <assets_path>/soundfont.sf2)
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
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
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
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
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
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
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
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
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
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    if (!_initialized) {
        return;
    }
    Mix_HaltChannel(-1);
    for (size_t ch = 0; ch < MAX_VOICES; ++ch) {
        _channelActive[ch] = false;
    }
}

bool SoundManager::isSoundPlaying(Colonize::SoundId id) const {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    if (!_initialized) {
        return false;
    }
    for (size_t ch = 0; ch < MAX_VOICES; ++ch) {
        if (_channelActive[ch] && _channelSounds[ch] == id) {
            if (Mix_Playing(static_cast<int>(ch)) > 0) {
                return true;
            }
        }
    }
    return false;
}

void SoundManager::disableMidiReverbInBuffer(std::vector<uint8_t>& midiBuffer) {
    if (midiBuffer.size() < 14 ||
        midiBuffer[0] != 'M' || midiBuffer[1] != 'T' ||
        midiBuffer[2] != 'h' || midiBuffer[3] != 'd') {
        return;
    }

    auto readU32 = [&](size_t offset) -> uint32_t {
        return (static_cast<uint32_t>(midiBuffer[offset]) << 24) |
               (static_cast<uint32_t>(midiBuffer[offset + 1]) << 16) |
               (static_cast<uint32_t>(midiBuffer[offset + 2]) << 8) |
               static_cast<uint32_t>(midiBuffer[offset + 3]);
    };

    const uint32_t headerLen = readU32(4);
    if (headerLen > midiBuffer.size() - 8) {
        return;
    }
    size_t pos = 8 + static_cast<size_t>(headerLen);

    while (pos + 8 <= midiBuffer.size()) {
        const bool isMTrk =
            (midiBuffer[pos] == 'M' && midiBuffer[pos + 1] == 'T' &&
             midiBuffer[pos + 2] == 'r' && midiBuffer[pos + 3] == 'k');
        const uint32_t chunkLen = readU32(pos + 4);
        const size_t chunkStart = pos + 8;
        size_t chunkEnd = (chunkLen <= midiBuffer.size() - chunkStart)
            ? (chunkStart + static_cast<size_t>(chunkLen))
            : midiBuffer.size();

        if (isMTrk) {
            size_t p = chunkStart;
            uint8_t runningStatus = 0;
            uint16_t activeChannels = 0;
            uint16_t noteSeenChannels = 0;
            uint16_t cc91Channels = 0;

            auto readBoundedVlq = [&](uint32_t& outLen) -> bool {
                outLen = 0;
                for (int bCount = 0; bCount < 4; ++bCount) {
                    if (p >= chunkEnd) {
                        return false;
                    }
                    const uint8_t c = midiBuffer[p++];
                    outLen = (outLen << 7) | (c & 0x7F);
                    if ((c & 0x80) == 0) {
                        return true;
                    }
                }
                return false;
            };

            while (p < chunkEnd) {
                while (p < chunkEnd) {
                    const uint8_t c = midiBuffer[p++];
                    if ((c & 0x80) == 0) {
                        break;
                    }
                }
                if (p >= chunkEnd) {
                    break;
                }

                uint8_t status = 0;
                const uint8_t b = midiBuffer[p];
                if ((b & 0x80) != 0) {
                    status = b;
                    ++p;
                    if (status < 0xF0) {
                        runningStatus = status;
                    } else {
                        runningStatus = 0;
                    }
                } else {
                    if (runningStatus == 0) {
                        break;
                    }
                    status = runningStatus;
                }

                if (status == 0xFF) {
                    if (p >= chunkEnd) break;
                    ++p; // Meta type
                    uint32_t metaLen = 0;
                    if (!readBoundedVlq(metaLen)) {
                        break;
                    }
                    p = (metaLen <= chunkEnd - p) ? (p + metaLen) : chunkEnd;
                } else if (status == 0xF0 || status == 0xF7) {
                    uint32_t sysLen = 0;
                    if (!readBoundedVlq(sysLen)) {
                        break;
                    }
                    p = (sysLen <= chunkEnd - p) ? (p + sysLen) : chunkEnd;
                } else if ((status & 0xF0) == 0xC0 || (status & 0xF0) == 0xD0) {
                    if (p >= chunkEnd) break;
                    activeChannels |= static_cast<uint16_t>(1u << (status & 0x0F));
                    ++p;
                } else if (status >= 0x80 && status <= 0xEF) {
                    if (p + 1 >= chunkEnd) break;
                    const uint8_t ch = static_cast<uint8_t>(status & 0x0F);
                    const uint16_t chBit = static_cast<uint16_t>(1u << ch);
                    activeChannels |= chBit;
                    if ((status & 0xF0) == 0x90 && midiBuffer[p + 1] > 0) {
                        noteSeenChannels |= chBit;
                    } else if ((status & 0xF0) == 0xB0 && midiBuffer[p] == 91) {
                        midiBuffer[p + 1] = 0;
                        if ((noteSeenChannels & chBit) == 0) {
                            cc91Channels |= chBit;
                        }
                    }
                    p += 2;
                } else {
                    break;
                }
            }

            const uint16_t missingMask = static_cast<uint16_t>(activeChannels & ~cc91Channels);
            const size_t actualChunkLen = chunkEnd - chunkStart;
            if (missingMask != 0 && chunkLen <= midiBuffer.size() - chunkStart) {
                std::vector<uint8_t> prefix;
                prefix.reserve(64);
                for (uint8_t ch = 0; ch < 16; ++ch) {
                    if ((missingMask & static_cast<uint16_t>(1u << ch)) != 0) {
                        prefix.push_back(0x00);
                        prefix.push_back(static_cast<uint8_t>(0xB0u | ch));
                        prefix.push_back(91);
                        prefix.push_back(0);
                    }
                }
                const size_t insBytes = prefix.size();
                if (actualChunkLen <= std::numeric_limits<uint32_t>::max() - insBytes) {
                    const uint32_t newChunkLen = static_cast<uint32_t>(actualChunkLen + insBytes);
                    midiBuffer[pos + 4] = static_cast<uint8_t>((newChunkLen >> 24) & 0xFF);
                    midiBuffer[pos + 5] = static_cast<uint8_t>((newChunkLen >> 16) & 0xFF);
                    midiBuffer[pos + 6] = static_cast<uint8_t>((newChunkLen >> 8) & 0xFF);
                    midiBuffer[pos + 7] = static_cast<uint8_t>(newChunkLen & 0xFF);
                    midiBuffer.insert(midiBuffer.begin() + static_cast<std::ptrdiff_t>(chunkStart),
                                      prefix.begin(), prefix.end());
                    chunkEnd += insBytes;
                }
            }
        }

        pos = chunkEnd;
    }
}

void SoundManager::playMusic(Colonize::MusicId id, bool loop) {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    playMusicLocked(id, loop, false);
}

void SoundManager::playMusicLocked(Colonize::MusicId id, bool loop, bool startPaused) {
    if (id == Colonize::MusicId::None || !_gsound.isLoaded()) {
        stopMusic();
        return;
    }

    auto midi = _gsound.createStandardMidi(id);
    playMidiLocked(midi, loop, 51, startPaused);
    _currentMusicId = _musicPlaying ? id : Colonize::MusicId::None;
}

void SoundManager::playMidi(const std::vector<uint8_t>& midiBuffer, bool loop, uint8_t bpm) {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    playMidiLocked(midiBuffer, loop, bpm, false);
}

void SoundManager::playMidiLocked(const std::vector<uint8_t>& midiBuffer, bool loop, uint8_t bpm, bool startPaused) {
    stopMusic();

    if (midiBuffer.empty()) {
        return;
    }

    _musicLoop = loop;
    _musicPlaying = true;
    _musicPaused = (_musicMuted || startPaused);
    _currentBpm = bpm > 0 ? bpm : 51;
    _playbackStartTime = SDL_GetTicks();
    _totalPausedMs = 0;
    _pauseStartTime = _musicPaused ? _playbackStartTime : 0;

    _currentMidiBuffer = midiBuffer;
    if (!_musicEchoEnabled) {
        disableMidiReverbInBuffer(_currentMidiBuffer);
    }
    if (!_initialized) {
        return;
    }

    // 1. Try SDL_mixer standard cross-platform MIDI loader first (Linux, Windows, or custom SF2)
    SDL_RWops* rw = SDL_RWFromConstMem(_currentMidiBuffer.data(), static_cast<int>(_currentMidiBuffer.size()));
    if (rw) {
        _currentMixMusic = Mix_LoadMUS_RW(rw, 1);
        if (_currentMixMusic) {
            applyVolumes();
            if (Mix_PlayMusic(_currentMixMusic, loop ? -1 : 1) == 0) {
                if (_musicPaused) {
                    Mix_PauseMusic();
                }
                return;
            }
            Mix_FreeMusic(_currentMixMusic);
            _currentMixMusic = nullptr;
        }
    }

#ifndef __APPLE__
    _musicPlaying = false;
    _musicPaused = false;
    _pauseStartTime = 0;
#endif

    // 2. On Apple platforms, fall back seamlessly to native AudioToolbox (built-in Roland GS synth)
#ifdef __APPLE__
    // Use AudioToolbox's default per-sequence AUGraph (DLSSynth -> DynamicsProcessor ->
    // DefaultOutput). When music echo is disabled, reverb is stripped at the MIDI level
    // (CC 91 zeroed above), and the graph is disposed together with its sequence in
    // stopMusic() so only one song can ever sound at a time.
    MusicPlayer player = nullptr;
    if (NewMusicPlayer(&player) == noErr) {
        MusicSequence sequence = nullptr;
        if (NewMusicSequence(&sequence) == noErr) {
            CFDataRef cfData = CFDataCreate(kCFAllocatorDefault, _currentMidiBuffer.data(), _currentMidiBuffer.size());
            OSStatus status = -1;
            if (cfData) {
                status = MusicSequenceFileLoadData(sequence, cfData, kMusicSequenceFile_MIDIType, 0);
                CFRelease(cfData);
            }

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
                if (!_musicPaused) {
                    const OSStatus startStatus = MusicPlayerStart(player);
                    if (startStatus != noErr) {
                        std::cerr << "[SoundManager] MusicPlayerStart failed: " << startStatus << std::endl;
                        stopMusic();
                    }
                }
            } else {
                std::cerr << "[SoundManager] MusicSequenceFileLoadData failed: " << status << std::endl;
                DisposeMusicSequence(sequence);
                DisposeMusicPlayer(player);
                _musicPlaying = false;
                _musicPaused = false;
                _pauseStartTime = 0;
            }
        } else {
            DisposeMusicPlayer(player);
            _musicPlaying = false;
            _musicPaused = false;
            _pauseStartTime = 0;
        }
    } else {
        _musicPlaying = false;
        _musicPaused = false;
        _pauseStartTime = 0;
    }
#else
    _musicPlaying = false;
    _musicPaused = false;
    _pauseStartTime = 0;
#endif
}

void SoundManager::stopMusic() {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    _musicPlaying = false;
    _musicPaused = false;
    _playingEventMusic = false;
    _currentMusicId = Colonize::MusicId::None;
    _nativeTrackLength = 0.0;

    if (_initialized) {
        Mix_HaltMusic();
    }
    if (_currentMixMusic) {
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
        // Disposing the sequence also stops and disposes its default AUGraph,
        // cutting off any hanging notes from the previous song.
        MusicSequence seq = static_cast<MusicSequence>(_nativeSequence);
        DisposeMusicSequence(seq);
        _nativeSequence = nullptr;
    }
#endif
}

void SoundManager::pauseMusic() {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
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
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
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
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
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
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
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
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    _musicStreamCallback = std::move(callback);
}

void SoundManager::applyVolumes() {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    if (!_initialized) {
        return;
    }
    int musicVol = _musicMuted ? 0 : static_cast<int>(_masterVolume * _musicVolume * MIX_MAX_VOLUME);
    Mix_VolumeMusic(musicVol);

    int sfxVol = _sfxMuted ? 0 : static_cast<int>(_masterVolume * _sfxVolume * MIX_MAX_VOLUME);
    Mix_Volume(-1, sfxVol);
}

void SoundManager::setMasterVolume(float volume) {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    _masterVolume = std::clamp(volume, 0.0f, 1.0f);
    applyVolumes();
}

void SoundManager::setSfxVolume(float volume) {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    _sfxVolume = std::clamp(volume, 0.0f, 1.0f);
    applyVolumes();
}

void SoundManager::setMusicVolume(float volume) {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    _musicVolume = std::clamp(volume, 0.0f, 1.0f);
    applyVolumes();
}

void SoundManager::setSfxMuted(bool muted) {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    _sfxMuted = muted;
    if (_sfxMuted) {
        stopAllSounds();
    }
    applyVolumes();
}

void SoundManager::setMusicMuted(bool muted) {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    _musicMuted = muted;
    if (_musicMuted) {
        pauseMusic();
    } else if (_musicPlaying && _musicPaused) {
        resumeMusic();
    }
    applyVolumes();
}

void SoundManager::setBackgroundMusicEnabled(bool enabled) {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    _backgroundMusicEnabled = enabled;
    _musicMuted = (!_backgroundMusicEnabled && !_eventMusicEnabled);
    if (!enabled) {
        _scheduler.setManualOverride(false);
        if (!_playingEventMusic && _musicPlaying) {
            stopMusic();
        }
    } else if (!_musicMuted && _musicPlaying && _musicPaused) {
        resumeMusic();
    }
    applyVolumes();
}

void SoundManager::setEventMusicEnabled(bool enabled) {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    _eventMusicEnabled = enabled;
    _musicMuted = (!_backgroundMusicEnabled && !_eventMusicEnabled);
    if (!enabled && _playingEventMusic) {
        stopMusic();
    } else if (enabled && !_musicMuted && _musicPlaying && _musicPaused) {
        resumeMusic();
    }
    applyVolumes();
}

void SoundManager::restartCurrentMusicPreservingState() {
    if (_initialized && _musicPlaying &&
        _currentMusicId != Colonize::MusicId::None &&
        (_musicPaused || isMusicPlaying())) {
        const bool wasEventMusic = _playingEventMusic;
        const bool wasPaused = _musicPaused;
        playMusicLocked(_currentMusicId, _musicLoop, wasPaused);
        if (_musicPlaying) {
            _playingEventMusic = wasEventMusic;
        }
    }
}

void SoundManager::setMusicEchoEnabled(bool enabled) {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    if (_musicEchoEnabled == enabled) {
        return;
    }
    _musicEchoEnabled = enabled;
    restartCurrentMusicPreservingState();
}

void SoundManager::syncFromGameState(const GameState& state) {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    setBackgroundMusicEnabled(state.isBackgroundMusicEnabled());
    setEventMusicEnabled(state.isEventMusicEnabled());
    setSoundEffectsEnabled(state.isSoundEffectsEnabled());
}

void SoundManager::syncFromClientConfig(const ClientConfig& config) {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    setMasterVolume(static_cast<float>(config.getMasterVolumePercent()) / 100.0f);
    setMusicVolume(static_cast<float>(config.getMusicVolumePercent()) / 100.0f);
    setSfxVolume(static_cast<float>(config.getSfxVolumePercent()) / 100.0f);
    const std::string targetPath =
        (config.isUseCustomSoundFontEnabled() && !config.getSoundFontPath().empty())
            ? config.getSoundFontPath()
            : _defaultSoundFontPath;
    if (targetPath != _soundFontPath) {
        const bool prevEcho = _musicEchoEnabled;
        _musicEchoEnabled = config.isMusicEchoEnabled();
        if (!setSoundFont(targetPath)) {
            _musicEchoEnabled = prevEcho;
            setMusicEchoEnabled(config.isMusicEchoEnabled());
        }
    } else {
        setMusicEchoEnabled(config.isMusicEchoEnabled());
    }
}

void SoundManager::playEventMusic(Colonize::MusicId id) {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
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
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    _scheduler.setManualOverride(true);
    _playingEventMusic = false;
    _musicMuted = false;
    applyVolumes();
    playMusic(id, true);
}

void SoundManager::clearManualTrackOverride() {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    _scheduler.setManualOverride(false);
}

void SoundManager::updateMusicScheduler(MusicContext context) {
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    _currentContext = context;
    if (!_initialized || _musicPaused || _musicMuted) {
        return;
    }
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
    std::lock_guard<std::recursive_mutex> lock(_musicMutex);
    if (path.empty()) {
        _soundFontPath.clear();
        Mix_SetSoundFonts("");
        restartCurrentMusicPreservingState();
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
    restartCurrentMusicPreservingState();
    return true;
}

} // namespace Viceroy

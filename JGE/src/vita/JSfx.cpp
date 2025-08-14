//-------------------------------------------------------------------------------------
//
// JGE is a hardware accelerated 2D game SDK for PSP/Windows.
// PS Vita Sound System Implementation
//
// Licensed under the BSD license, see LICENSE in JGE root for details.
//
// Copyright (c) 2007 James Hui (a.k.a. Dr.Watson) <jhkhui@gmail.com>
//
//-------------------------------------------------------------------------------------

#include "../../include/JSoundSystem.h"
#include "../../include/JFileSystem.h"
#include "../../include/JAudio.h"
#include "../../include/JMP3.h"
#include <string>

using std::string;

//////////////////////////////////////////////////////////////////////////
// JMusic - Gestion de la musique
//////////////////////////////////////////////////////////////////////////

JMusic::JMusic()
{
    mTrack = NULL;
}

JMusic::~JMusic()
{
    JSoundSystem::GetInstance()->StopMusic(this);
    if (mTrack)
    {
        delete mTrack;
        mTrack = NULL;
    }
}

void JMusic::Update()
{
    if (mTrack)
    {
        mTrack->update();
    }
}

int JMusic::getPlayTime()
{
    if (mTrack) 
        return mTrack->playTime();
    return 0;
}

//////////////////////////////////////////////////////////////////////////
// JSample - Gestion des échantillons audio
//////////////////////////////////////////////////////////////////////////

JSample::JSample()
{
    mSample = NULL;
}

JSample::~JSample()
{
    if (mSample)
    {
        releaseWaveData(mSample);
        delete mSample;
        mSample = NULL;
    }
}

unsigned long JSample::fileSize()
{
    if (mSample)
        return mSample->fileSize;
    return 0;
}

//////////////////////////////////////////////////////////////////////////
// JSoundSystem - Système audio principal
//////////////////////////////////////////////////////////////////////////

JSoundSystem* JSoundSystem::mInstance = NULL;

JSoundSystem* JSoundSystem::GetInstance()
{
    if (mInstance == NULL)
    {
        mInstance = new JSoundSystem();
        mInstance->InitSoundSystem();
    }
    return mInstance;
}

void JSoundSystem::Destroy()
{
    if (mInstance)
    {
        mInstance->DestroySoundSystem();
        delete mInstance;
        mInstance = NULL;
    }
}

JSoundSystem::JSoundSystem()
{
    mCurrentMusic = NULL;
    mCurrentSample = NULL;
    mVolume = 100;
    mMusicVolume = 100;
    mSampleVolume = 100;
    mChannel = 0;
}

JSoundSystem::~JSoundSystem()
{
}

void JSoundSystem::InitSoundSystem()
{
    // Initialiser le système audio bas niveau
    audioInit();
    
    // Définir le volume initial
    SetVolume(mVolume);
}

void JSoundSystem::DestroySoundSystem()
{
    // Arrêter toute la musique en cours
    if (mCurrentMusic)
    {
        StopMusic(mCurrentMusic);
        mCurrentMusic = NULL;
    }
    
    // Détruire le système audio bas niveau
    audioDestroy();
}

JMusic* JSoundSystem::LoadMusic(const char* fileName)
{
    if (!fileName) return NULL;
    
    string fullPath = JFileSystem::GetInstance()->GetResourceFile(fileName);
    
    JMusic* music = new JMusic();
    if (music)
    {
        music->mTrack = new JMP3();
        if (music->mTrack)
        {
            if (!music->mTrack->load(fullPath))
            {
                delete music->mTrack;
                music->mTrack = NULL;
            }
        }
    }
    
    return music;
}

void JSoundSystem::PlayMusic(JMusic* music, bool looping)
{
    if (!music || !music->mTrack) return;
    
    // Arrêter la musique précédente si nécessaire
    if (mCurrentMusic && mCurrentMusic != music)
    {
        StopMusic(mCurrentMusic);
    }
    
    mCurrentMusic = music;
    
    // Lancer la lecture via le système MP3
    PlayMP3(music->mTrack, looping);
}

void JSoundSystem::StopMusic(JMusic* music)
{
    if (!music) return;
    
    if (music->mTrack)
    {
        StopMP3();
    }
    
    if (mCurrentMusic == music)
    {
        mCurrentMusic = NULL;
    }
}

void JSoundSystem::ResumeMusic(JMusic* music)
{
    if (!music || !music->mTrack) return;
    
    ResumeMP3(music->mTrack);
}

void JSoundSystem::PauseMusic(JMusic* music)
{
    if (!music || !music->mTrack) return;
    
    // Pause via l'interface MP3
    music->mTrack->pause();
}

JSample* JSoundSystem::LoadSample(const char* fileName)
{
    if (!fileName) return NULL;
    
    // Créer le nom de fichier complet
    string fullPath = JFileSystem::GetInstance()->GetResourceFile(fileName);
    char* cFilename = (char*)fullPath.c_str();
    
    JSample* sample = new JSample();
    if (sample)
    {
        sample->mSample = new WAVDATA();
        if (sample->mSample)
        {
            if (!loadWaveData(sample->mSample, cFilename, 1))  // Charger en mémoire
            {
                delete sample->mSample;
                sample->mSample = NULL;
            }
        }
    }
    
    return sample;
}

void JSoundSystem::PlaySample(JSample* sample)
{
    if (!sample || !sample->mSample) return;
    
    // Jouer l'échantillon via le système WAV
    int channel = playWaveMem(sample->mSample, 0);  // Pas de boucle par défaut
    
    // Optionnel : garder une trace du canal pour contrôle du volume
    if (channel >= 0)
    {
        mChannel = channel;
    }
}

void JSoundSystem::SetVolume(int volume)
{
    if (volume < 0) volume = 0;
    if (volume > 100) volume = 100;
    
    mVolume = volume;
    
    // Appliquer le volume au système audio
    setPspVolume(volume);
}

void JSoundSystem::SetMusicVolume(int volume)
{
    if (volume < 0) volume = 0;
    if (volume > 100) volume = 100;
    
    mMusicVolume = volume;
    
    // Le volume de musique est géré via le port MP3
    // Pour l'instant, on utilise le volume global
    int globalVolume = (mVolume * mMusicVolume) / 100;
    setPspVolume(globalVolume);
}

void JSoundSystem::SetSfxVolume(int volume)
{
    if (volume < 0) volume = 0;
    if (volume > 100) volume = 100;
    
    mSampleVolume = volume;
    
    // Le volume des effets sonores est géré via les canaux WAV
    // Pour l'instant, on utilise le volume global
    int globalVolume = (mVolume * mSampleVolume) / 100;
    setPspVolume(globalVolume);
}
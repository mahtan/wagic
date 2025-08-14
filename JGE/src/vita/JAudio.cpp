//-------------------------------------------------------------------------------------
//
// JGE is a hardware accelerated 2D game SDK for PSP/Windows.
// PS Vita Audio Implementation
//
// Licensed under the BSD license, see LICENSE in JGE root for details.
//
//-------------------------------------------------------------------------------------

#include <psp2/audioout.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/io/fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../include/JGE.h"
#include "../../include/JAudio.h"
#include "../../include/JMP3.h"
#include "../../include/JFileSystem.h"

//////////////////////////////////////////////////////////////////////////
// Configuration audio PS Vita
//////////////////////////////////////////////////////////////////////////
#define VITA_AUDIO_SAMPLE_RATE 44100
#define VITA_AUDIO_SAMPLES 512
#define VITA_AUDIO_VOLUME 0x8000

//////////////////////////////////////////////////////////////////////////
// Variables globales (compatibilité PSP)
//////////////////////////////////////////////////////////////////////////
unsigned long g_MP3CodecBuffer[65] __attribute__((aligned(64)));
short g_DecoderBuffer[SAMPLE_PER_FRAME<<1] __attribute__((aligned(64)));
short g_DecodedDataOutputBuffer[SAMPLE_PER_FRAME<<2] __attribute__((aligned(64)));

bool g_MP3DecoderOK = false;
bool g_GotEDRAM = false;

JMP3* g_CurrentMP3 = NULL;

//////////////////////////////////////////////////////////////////////////
// Variables pour les canaux WAV
//////////////////////////////////////////////////////////////////////////
WAVDATA* p_currentWav[NUMBER_WAV_CHANNELS];
WAVDATA currentWav[NUMBER_WAV_CHANNELS];

// Ports audio PS Vita (un par canal)
static int audioPort[NUMBER_WAV_CHANNELS] = {-1, -1, -1};
static int mp3Port = -1;

// Threads audio
static SceUID audioThreads[NUMBER_WAV_CHANNELS] = {-1, -1, -1};
static SceUID mp3Thread = -1;
static bool audioThreadRunning[NUMBER_WAV_CHANNELS] = {false, false, false};
static bool mp3ThreadRunning = false;

// Buffers audio
static short* audioBuffer[NUMBER_WAV_CHANNELS][2];
static int currentBuffer[NUMBER_WAV_CHANNELS] = {0, 0, 0};

//////////////////////////////////////////////////////////////////////////
// Thread de lecture audio pour chaque canal
//////////////////////////////////////////////////////////////////////////
static int audioPlaybackThread(SceSize args, void *argp)
{
    int channel = *(int*)argp;
    
    // Allouer les buffers
    audioBuffer[channel][0] = (short*)memalign(64, VITA_AUDIO_SAMPLES * 2 * sizeof(short));
    audioBuffer[channel][1] = (short*)memalign(64, VITA_AUDIO_SAMPLES * 2 * sizeof(short));
    
    while (audioThreadRunning[channel])
    {
        // Remplir le buffer courant
        short* buffer = audioBuffer[channel][currentBuffer[channel]];
        memset(buffer, 0, VITA_AUDIO_SAMPLES * 2 * sizeof(short));
        
        // Callback pour remplir le buffer avec les données audio
        audioOutCallback(channel, buffer, VITA_AUDIO_SAMPLES * 2 * sizeof(short));
        
        // Envoyer le buffer au port audio
        if (audioPort[channel] >= 0)
        {
            sceAudioOutOutput(audioPort[channel], buffer);
        }
        
        // Alterner les buffers
        currentBuffer[channel] = 1 - currentBuffer[channel];
    }
    
    // Libérer les buffers
    free(audioBuffer[channel][0]);
    free(audioBuffer[channel][1]);
    
    return 0;
}

//////////////////////////////////////////////////////////////////////////
// Fonctions de gestion du volume
//////////////////////////////////////////////////////////////////////////
void setPspVolume(int volume)
{
    // Ajuster le volume pour PS Vita (0-32768)
    int vitaVolume = (volume * 32768) / 100;
    
    for (int i = 0; i < NUMBER_WAV_CHANNELS; i++)
    {
        if (audioPort[i] >= 0)
        {
            sceAudioOutSetVolume(audioPort[i], 
                SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH,
                &vitaVolume);
        }
    }
    
    if (mp3Port >= 0)
    {
        sceAudioOutSetVolume(mp3Port,
            SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH,
            &vitaVolume);
    }
}

//////////////////////////////////////////////////////////////////////////
// Fonctions de gestion des fichiers WAV
//////////////////////////////////////////////////////////////////////////
char loadWaveData(WAVDATA* p_wav, char* fileName, char memLoad)
{
    JFileSystem* fileSystem = JFileSystem::GetInstance();
    if (!fileSystem->OpenFile(fileName))
        return 0;
    
    memset(p_wav, 0, sizeof(WAVDATA));
    
    // Lire l'en-tête WAV
    char head[256];
    memset(head, 0, 256);
    fileSystem->ReadFile(head, 20);
    
    // Vérifier RIFF
    char string[8];
    memset(string, 0, 8);
    memcpy(string, head, 4);
    if (strcmp(string, "RIFF") != 0)
    {
        fileSystem->CloseFile();
        return 0;
    }
    
    // Vérifier WAVE
    memset(string, 0, 8);
    memcpy(string, head + 8, 4);
    if (strcmp(string, "WAVE") != 0)
    {
        fileSystem->CloseFile();
        return 0;
    }
    
    // Vérifier fmt
    memset(string, 0, 8);
    memcpy(string, head + 12, 3);
    if (strcmp(string, "fmt") != 0)
    {
        fileSystem->CloseFile();
        return 0;
    }
    
    // Lire la taille du format
    int fmtSize = 0;
    memcpy(&fmtSize, head + 16, 4);
    fileSystem->ReadFile(head + 20, fmtSize);
    p_wav->headSize = 20 + fmtSize;
    
    // Chercher le chunk data
    while (1)
    {
        fileSystem->ReadFile(head + p_wav->headSize, 4);
        memset(string, 0, 8);
        memcpy(string, head + p_wav->headSize, 4);
        p_wav->headSize += 4;
        
        if (strcmp(string, "data") != 0)
        {
            fileSystem->ReadFile(head + p_wav->headSize, 4);
            memcpy(&fmtSize, head + p_wav->headSize, 4);
            p_wav->headSize += 4;
            fileSystem->ReadFile(head + p_wav->headSize, fmtSize);
            p_wav->headSize += fmtSize;
        }
        else
        {
            fileSystem->ReadFile(head + p_wav->headSize, 4);
            p_wav->headSize += 4;
            break;
        }
        
        if (p_wav->headSize > 191)
        {
            fileSystem->CloseFile();
            return 0;
        }
    }
    
    // Extraire les informations du WAV
    strcpy(p_wav->fullName, fileName);
    memcpy(&p_wav->fileSize, head + 4, 4);
    memcpy(&p_wav->format, head + 20, 2);
    memcpy(&p_wav->channelCount, head + 22, 2);
    
    if (p_wav->channelCount != 1 && p_wav->channelCount != 2)
    {
        fileSystem->CloseFile();
        return 0;
    }
    
    memcpy(&p_wav->samplePerSecond, head + 24, 4);
    memcpy(&p_wav->bytePerSecond, head + 28, 4);
    memcpy(&p_wav->bytePerSample, head + 32, 2);
    p_wav->bytePerSample = p_wav->bytePerSample / p_wav->channelCount;
    
    if (p_wav->bytePerSample != 1 && p_wav->bytePerSample != 2)
    {
        fileSystem->CloseFile();
        return 0;
    }
    
    p_wav->nSample = 44100 / p_wav->samplePerSecond;
    p_wav->sizeStep = 4096 / p_wav->nSample * p_wav->channelCount / 2 * p_wav->bytePerSample / 2;
    memcpy(&p_wav->soundSize, head + p_wav->headSize - 4, 4);
    
    // Charger en mémoire si demandé
    if (memLoad)
    {
        if (p_wav->soundSize > 4096000)
        {
            fileSystem->CloseFile();
            return 0;
        }
        
        p_wav->buffer = (char*)malloc(p_wav->soundSize);
        if (!p_wav->buffer)
        {
            fileSystem->CloseFile();
            return 0;
        }
        
        fileSystem->ReadFile(p_wav->buffer, p_wav->soundSize);
        p_wav->fd = -1;
    }
    else
    {
        // Mode streaming - allouer un petit buffer pour lire par chunks
        const int streamBufferSize = 65536; // 64KB buffer
        p_wav->buffer = (char*)malloc(streamBufferSize);
        if (!p_wav->buffer)
        {
            fileSystem->CloseFile();
            return 0;
        }
        
        // Lire le premier chunk
        int bytesToRead = (p_wav->soundSize < streamBufferSize) ? p_wav->soundSize : streamBufferSize;
        fileSystem->ReadFile(p_wav->buffer, bytesToRead);
        
        // Sauvegarder le nom de fichier pour recharger plus tard
        p_wav->fd = 1; // Indicateur de mode streaming
        p_wav->sizeStep = streamBufferSize; // Réutiliser pour stocker la taille du buffer
    }
    
    fileSystem->CloseFile();
    p_wav->bytePosition = 0;
    
    return 1;
}

void releaseWaveData(WAVDATA* p_wav)
{
    if (!p_wav) return;
    
    stopWaveMem(p_wav);
    
    if (p_wav->buffer)
    {
        free(p_wav->buffer);
        p_wav->buffer = NULL;
    }
    
    memset(p_wav, 0, sizeof(WAVDATA));
}

//////////////////////////////////////////////////////////////////////////
// Callbacks audio
//////////////////////////////////////////////////////////////////////////
void audioOutCallback(int channel, void* buf, unsigned int length)
{
    if (channel >= NUMBER_WAV_CHANNELS) return;
    
    short* outputBuffer = (short*)buf;
    int samplesRequested = length / (2 * sizeof(short));  // Stéréo
    
    // Mixer les données du canal
    WAVDATA* wav = NULL;
    
    // Vérifier le WAV chargé en mémoire
    if (p_currentWav[channel])
    {
        wav = p_currentWav[channel];
    }
    else if (currentWav[channel].fullName[0])
    {
        wav = &currentWav[channel];
    }
    
    if (!wav || !wav->buffer || (wav->flag & PW_PAUSE))
    {
        // Silence si pas de son ou en pause
        memset(outputBuffer, 0, length);
        return;
    }
    
    // Copier les données audio
    int samplesAvailable = (wav->soundSize - wav->bytePosition) / (wav->channelCount * wav->bytePerSample);
    int samplesToPlay = (samplesRequested < samplesAvailable) ? samplesRequested : samplesAvailable;
    
    if (wav->channelCount == 2 && wav->bytePerSample == 2)
    {
        // Stéréo 16-bit
        short* sourceData = (short*)(wav->buffer + wav->bytePosition);
        memcpy(outputBuffer, sourceData, samplesToPlay * 2 * sizeof(short));
        wav->bytePosition += samplesToPlay * 2 * sizeof(short);
    }
    else if (wav->channelCount == 1 && wav->bytePerSample == 2)
    {
        // Mono 16-bit -> Stéréo
        short* sourceData = (short*)(wav->buffer + wav->bytePosition);
        for (int i = 0; i < samplesToPlay; i++)
        {
            outputBuffer[i * 2] = sourceData[i];
            outputBuffer[i * 2 + 1] = sourceData[i];
        }
        wav->bytePosition += samplesToPlay * sizeof(short);
    }
    else if (wav->channelCount == 2 && wav->bytePerSample == 1)
    {
        // Stéréo 8-bit -> 16-bit
        unsigned char* sourceData = (unsigned char*)(wav->buffer + wav->bytePosition);
        for (int i = 0; i < samplesToPlay; i++)
        {
            // Convertir 8-bit non signé vers 16-bit signé
            outputBuffer[i * 2] = (short)((sourceData[i * 2] - 128) << 8);
            outputBuffer[i * 2 + 1] = (short)((sourceData[i * 2 + 1] - 128) << 8);
        }
        wav->bytePosition += samplesToPlay * 2;
    }
    else if (wav->channelCount == 1 && wav->bytePerSample == 1)
    {
        // Mono 8-bit -> Stéréo 16-bit
        unsigned char* sourceData = (unsigned char*)(wav->buffer + wav->bytePosition);
        for (int i = 0; i < samplesToPlay; i++)
        {
            short sample = (short)((sourceData[i] - 128) << 8);
            outputBuffer[i * 2] = sample;
            outputBuffer[i * 2 + 1] = sample;
        }
        wav->bytePosition += samplesToPlay;
    }
    else
    {
        // Formats non supportés
        memset(outputBuffer, 0, length);
    }
    
    // Gérer la fin du son
    if (wav->bytePosition >= wav->soundSize)
    {
        if (wav->flag & PW_REPLAY)
        {
            // Boucle
            wav->bytePosition = 0;
        }
        else
        {
            // Arrêt
            stopWaveMem(channel);
        }
    }
}

void audioOutCallback_0(void* buf, unsigned int length, void *userdata)
{
    audioOutCallback(0, buf, length);
}

void audioOutCallback_1(void* buf, unsigned int length, void *userdata)
{
    audioOutCallback(1, buf, length);
}

void audioOutCallback_2(void* buf, unsigned int length, void *userdata)
{
    audioOutCallback(2, buf, length);
}

//////////////////////////////////////////////////////////////////////////
// Fonctions de lecture WAV
//////////////////////////////////////////////////////////////////////////
char playWaveFile(int channel, char* fullName, unsigned long flag)
{
    if (channel >= NUMBER_WAV_CHANNELS) return 0;
    
    stopWaveMem(channel);
    
    if (currentWav[channel].fullName[0])
        releaseWaveData(&currentWav[channel]);
    
    // Choisir le mode en fonction de la taille du fichier
    // Fichiers > 1MB utilisent le streaming
    JFileSystem* fileSystem = JFileSystem::GetInstance();
    bool useStreaming = false;
    if (fileSystem->OpenFile(fullName))
    {
        int fileSize = fileSystem->GetFileSize();
        useStreaming = (fileSize > 1048576); // 1MB
        fileSystem->CloseFile();
    }
    
    if (!loadWaveData(&currentWav[channel], fullName, useStreaming ? 0 : 1))
        return 0;
    
    currentWav[channel].flag = flag;
    currentWav[channel].bytePosition = 0;
    
    return 1;
}

void stopWaveFile(int channel)
{
    if (channel >= NUMBER_WAV_CHANNELS) return;
    
    if (currentWav[channel].fullName[0])
    {
        releaseWaveData(&currentWav[channel]);
    }
}

int playWaveMem(WAVDATA* p_wav, unsigned long flag)
{
    if (!p_wav) return -1;
    
    for (int i = 0; i < NUMBER_WAV_CHANNELS; i++)
    {
        if (p_currentWav[i] == NULL)
        {
            if (!p_wav->soundSize) return -1;
            
            p_currentWav[i] = p_wav;
            p_currentWav[i]->flag = flag;
            p_currentWav[i]->bytePosition = 0;
            return i;
        }
    }
    
    return -1;
}

void stopWaveMem(WAVDATA* pWav)
{
    for (int i = 0; i < NUMBER_WAV_CHANNELS; ++i)
    {
        if (p_currentWav[i] == pWav)
        {
            stopWaveMem(i);
        }
    }
}

void stopWaveMem(int channel)
{
    if (channel < NUMBER_WAV_CHANNELS)
    {
        p_currentWav[channel] = NULL;
    }
}

void setChannelFlag(int channel, int flag)
{
    if (channel >= NUMBER_WAV_CHANNELS) return;
    
    WAVDATA* p_wav = NULL;
    
    if (!currentWav[channel].fullName[0])
    {
        if (!p_currentWav[channel]) return;
        p_wav = p_currentWav[channel];
        if (!p_wav->fullName[0]) return;
    }
    else
    {
        p_wav = &currentWav[channel];
    }
    
    p_wav->flag = flag;
}

//////////////////////////////////////////////////////////////////////////
// Fonctions d'initialisation/destruction
//////////////////////////////////////////////////////////////////////////
void audioInit()
{
    // Initialiser les structures WAV
    for (int i = 0; i < NUMBER_WAV_CHANNELS; i++)
    {
        memset(&currentWav[i], 0, sizeof(WAVDATA));
        p_currentWav[i] = NULL;
        
        // Ouvrir un port audio pour chaque canal
        audioPort[i] = sceAudioOutOpenPort(
            SCE_AUDIO_OUT_PORT_TYPE_BGM,
            VITA_AUDIO_SAMPLES,
            VITA_AUDIO_SAMPLE_RATE,
            SCE_AUDIO_OUT_MODE_STEREO);
        
        if (audioPort[i] >= 0)
        {
            // Créer un thread de lecture pour ce canal
            audioThreadRunning[i] = true;
            static int channelIds[NUMBER_WAV_CHANNELS] = {0, 1, 2};
            
            char threadName[32];
            snprintf(threadName, sizeof(threadName), "JGE_Audio_%d", i);
            
            audioThreads[i] = sceKernelCreateThread(
                threadName,
                audioPlaybackThread,
                0x10000100,
                0x10000,
                0,
                0,
                NULL);
            
            if (audioThreads[i] >= 0)
            {
                sceKernelStartThread(audioThreads[i], sizeof(int), &channelIds[i]);
            }
        }
    }
    
    // Initialiser le MP3
    JMP3::init();
    
    // Ouvrir un port pour le MP3
    mp3Port = sceAudioOutOpenPort(
        SCE_AUDIO_OUT_PORT_TYPE_MAIN,
        VITA_AUDIO_SAMPLES,
        VITA_AUDIO_SAMPLE_RATE,
        SCE_AUDIO_OUT_MODE_STEREO);
}

void audioDestroy()
{
    // Arrêter tous les threads audio
    for (int i = 0; i < NUMBER_WAV_CHANNELS; i++)
    {
        if (audioThreads[i] >= 0)
        {
            audioThreadRunning[i] = false;
            sceKernelWaitThreadEnd(audioThreads[i], NULL, NULL);
            sceKernelDeleteThread(audioThreads[i]);
            audioThreads[i] = -1;
        }
        
        if (audioPort[i] >= 0)
        {
            sceAudioOutReleasePort(audioPort[i]);
            audioPort[i] = -1;
        }
        
        if (currentWav[i].fullName[0])
        {
            releaseWaveData(&currentWav[i]);
        }
    }
    
    // Fermer le port MP3
    if (mp3Port >= 0)
    {
        sceAudioOutReleasePort(mp3Port);
        mp3Port = -1;
    }
    
    // Détruire le MP3
    JMP3::destroy();
}

//////////////////////////////////////////////////////////////////////////
// Fonctions MP3
//////////////////////////////////////////////////////////////////////////
static int mp3DecoderThread(SceSize args, void *argp)
{
    JMP3* mp3 = NULL;
    
    // Allouer les buffers MP3
    short* mp3Buffer[2];
    mp3Buffer[0] = (short*)memalign(64, VITA_AUDIO_SAMPLES * 2 * sizeof(short));
    mp3Buffer[1] = (short*)memalign(64, VITA_AUDIO_SAMPLES * 2 * sizeof(short));
    int currentMp3Buffer = 0;
    
    while (mp3ThreadRunning && (mp3 = JMP3::mInstance))
    {
        if (!mp3->m_paused)
        {
            // Remplir le buffer avec les données MP3 décodées
            short* buffer = mp3Buffer[currentMp3Buffer];
            memset(buffer, 0, VITA_AUDIO_SAMPLES * 2 * sizeof(short));
            
            // Remplir les buffers MP3
            if (mp3->fillBuffers())
            {
                // Copier les données décodées depuis le buffer de sortie du MP3
                int samplesToCopy = (mp3->m_lastDecoded < VITA_AUDIO_SAMPLES) ? mp3->m_lastDecoded : VITA_AUDIO_SAMPLES;
                
                if (mp3->m_numChannels == 2)
                {
                    // Stéréo
                    memcpy(buffer, mp3->m_outBuffer, samplesToCopy * 2 * sizeof(short));
                }
                else if (mp3->m_numChannels == 1)
                {
                    // Mono vers stéréo
                    for (int i = 0; i < samplesToCopy; i++)
                    {
                        buffer[i * 2] = mp3->m_outBuffer[i];
                        buffer[i * 2 + 1] = mp3->m_outBuffer[i];
                    }
                }
            }
            
            // Mise à jour des statistiques
            mp3->update();
            
            // Envoyer au port audio
            if (mp3Port >= 0)
            {
                sceAudioOutOutput(mp3Port, buffer);
            }
            
            currentMp3Buffer = 1 - currentMp3Buffer;
        }
        else
        {
            sceKernelDelayThread(10000);
        }
    }
    
    // Libérer les buffers
    free(mp3Buffer[0]);
    free(mp3Buffer[1]);
    
    return 0;
}

void PlayMP3(JMP3* mp3, bool looping)
{
    if (mp3Thread >= 0)
    {
        StopMP3();
    }
    
    JMP3::mInstance = mp3;
    
    if (mp3)
    {
        mp3->setLoop(looping);
        mp3->play();
        
        // Créer le thread de décodage MP3
        mp3ThreadRunning = true;
        mp3Thread = sceKernelCreateThread(
            "JGE_MP3_Decoder",
            mp3DecoderThread,
            0x10000100,
            0x10000,
            0,
            0,
            NULL);
        
        if (mp3Thread >= 0)
        {
            sceKernelStartThread(mp3Thread, 0, NULL);
        }
    }
}

void StopMP3()
{
    JMP3* mp3 = JMP3::mInstance;
    
    if (mp3)
    {
        mp3->pause();
        
        if (mp3Thread >= 0)
        {
            mp3ThreadRunning = false;
            sceKernelWaitThreadEnd(mp3Thread, NULL, NULL);
            sceKernelDeleteThread(mp3Thread);
            mp3Thread = -1;
        }
        
        mp3->unload();
        JMP3::mInstance = NULL;
    }
}

void ResumeMP3(JMP3* mp3)
{
    if (mp3)
    {
        mp3->play();
    }
}

int decodeThread2(int args, void *argp)
{
    // Thread de décodage MP3 (compatible avec l'interface PSP)
    return mp3DecoderThread(args, argp);
}

void MP3AudioOutCallback(void* buf, unsigned int length, void *userdata)
{
    // Callback MP3 (à implémenter si nécessaire)
    memset(buf, 0, length);
}

void ReleaseMP3Decoder()
{
    StopMP3();
    g_MP3DecoderOK = false;
}
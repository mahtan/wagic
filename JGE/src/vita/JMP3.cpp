// Stub temporaire pour JMP3.cpp PS Vita
// Décodage MP3 pour PS Vita

#include <psp2/audioout.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/io/fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../include/JAudio.h"
#include "../../include/JFileSystem.h"
#include "../../include/JMP3.h"
#include "../../include/JLogger.h"

//////////////////////////////////////////////////////////////////////////
// Variables statiques
//////////////////////////////////////////////////////////////////////////

JMP3* JMP3::mInstance = NULL;
bool JMP3::init_done = false;

//////////////////////////////////////////////////////////////////////////
// Initialisation
//////////////////////////////////////////////////////////////////////////

void JMP3::init() {
    if (!init_done) {
        init_done = loadModules();
    }
}

void JMP3::destroy() {
    if (mInstance) {
        delete mInstance;
        mInstance = NULL;
    }
    init_done = false;
}

JMP3::JMP3() :
    m_volume(0x8000), // Volume max PS Vita
    m_samplesPlayed(0), 
    m_paused(true),
    m_channel(-1),
    m_mp3Handle(-1),
    m_fileHandle(-1),
    m_fileSize(0),
    m_numChannels(2),
    m_samplingRate(44100),
    m_loop(false),
    m_lastDecoded(0),
    m_playTime(0)
{
    memset(m_fileName, 0, sizeof(m_fileName));
}

JMP3::~JMP3() {
    unload();
}

bool JMP3::loadModules() {
    JLOG("loading Audio modules (PS Vita)");
    
    // Stub : Sur PS Vita, pas besoin de charger des modules comme sur PSP
    // Les APIs audio sont directement disponibles
    
    JLOG("Audio modules loaded (PS Vita)");
    return true;
}

//////////////////////////////////////////////////////////////////////////
// Gestion des buffers
//////////////////////////////////////////////////////////////////////////

bool JMP3::fillBuffers() {
    if (!init_done || m_paused || m_fileHandle < 0) {
        return false;
    }
    
    // Lire des données brutes du fichier MP3
    int bytesToRead = m_inBufferSize;
    if (bytesToRead > (m_fileSize - sceIoLseek(m_fileHandle, 0, SCE_SEEK_CUR))) {
        bytesToRead = m_fileSize - sceIoLseek(m_fileHandle, 0, SCE_SEEK_CUR);
    }
    
    if (bytesToRead <= 0) {
        if (m_loop) {
            // Retour au début pour la boucle
            sceIoLseek(m_fileHandle, GetID3TagSize(m_fileName), SCE_SEEK_SET);
            return true;
        }
        return false;
    }
    
    // Lire les données depuis le fichier
    int bytesRead = sceIoRead(m_fileHandle, m_inBuffer, bytesToRead);
    if (bytesRead <= 0) {
        return false;
    }
    
    // Stub de décodage : pour l'instant, remplir avec du silence
    // Un vrai décodeur MP3 traiterait m_inBuffer et remplirait m_outBuffer
    memset(m_outBuffer, 0, m_outBufferSize * sizeof(short));
    m_lastDecoded = 1152; // Taille standard d'une frame MP3
    
    return true;
}

int JMP3::GetID3TagSize(char *fname) 
{
    // Stub : taille tag ID3
    SceUID fd;
    char header[10];
    int size = 0;
    
    fd = sceIoOpen(fname, SCE_O_RDONLY, 0777);
    if (fd < 0) 
        return 0;

    sceIoRead(fd, header, sizeof(header));
    sceIoClose(fd);

    if (!strncmp((char*)header, "ea3", 3) || !strncmp((char*)header, "EA3", 3) 
      ||!strncmp((char*)header, "ID3", 3)) 
    {
        // Calcul taille depuis syncsafe int
        size = header[6];
        size = (size<<7) | header[7];
        size = (size<<7) | header[8];
        size = (size<<7) | header[9];

        size += 10;

        if (header[5] & 0x10) // has footer
            size += 10;
         return size;
    }
    return 0;
}

//////////////////////////////////////////////////////////////////////////
// Chargement/déchargement
//////////////////////////////////////////////////////////////////////////

bool JMP3::load(const std::string& filename, int inBufferSize, int outBufferSize) {
    if (!init_done) {
        return false;
    }
    
    // Décharger le fichier précédent s'il existe
    unload();
    
    // Ouverture du fichier
    m_fileHandle = sceIoOpen(filename.c_str(), SCE_O_RDONLY, 0777);
    if (m_fileHandle < 0)
        return false;

    // Copie du nom de fichier complet
    strncpy(m_fileName, filename.c_str(), sizeof(m_fileName) - 1);
    m_fileName[sizeof(m_fileName) - 1] = '\0';

    // Taille du fichier
    m_fileSize = sceIoLseek(m_fileHandle, 0, SCE_SEEK_END);
    
    // Se positionner après les tags ID3
    int id3Size = GetID3TagSize(m_fileName);
    sceIoLseek(m_fileHandle, id3Size, SCE_SEEK_SET);

    // Initialiser les tailles des buffers
    m_inBufferSize = inBufferSize;
    m_outBufferSize = outBufferSize;
    
    // Configuration audio par défaut
    m_numChannels = 2;
    m_samplingRate = 44100;
    m_samplesPlayed = 0;
    m_playTime = 0;
    m_paused = true;
    
    return true;
}

bool JMP3::unload() {
    JLOG("Start JMP3::unload (PS Vita stub)");
    
    if (!init_done) {
        JLOG("JMP3::unload called but init_done is false!");
        return false;
    }
    
    // Libération canal audio
    if (m_channel >= 0) {
        // TODO : libérer canal audio PS Vita
        // sceAudioOutReleasePort(m_channel);
        m_channel = -1;
    }

    // Fermeture fichier
    if (m_fileHandle >= 0) {
        sceIoClose(m_fileHandle);
        m_fileHandle = -1;
    }

    JLOG("End JMP3::unload (PS Vita stub)");
    return true;
}

//////////////////////////////////////////////////////////////////////////
// Lecture/mise à jour
//////////////////////////////////////////////////////////////////////////

bool JMP3::update() {
    if (!init_done) {
        return false;
    }
    
    // Stub : mise à jour décodage MP3
    if (!m_paused) {
        // TODO : décodage et sortie audio réelle
        m_samplesPlayed += 1152; // Taille frame MP3 typique
        m_playTime = (m_samplingRate > 0) ? (m_samplesPlayed / (m_samplingRate/1000)) : 0;
    }
    
    return true;
}

bool JMP3::play() {
    return (m_paused = false);
}

bool JMP3::pause() {
    return (m_paused = true);
}

bool JMP3::setLoop(bool loop) {
    JLOG("Start JMP3::setLoop (PS Vita stub)");
    
    if (!init_done) {
        JLOG("JMP3::setLoop called but init_done is false!");
        return false;
    }
    
    m_loop = loop;
    
    JLOG("End JMP3::setLoop (PS Vita stub)");   
    return true;
}

int JMP3::setVolume(int volume) {
    return (m_volume = volume);
}

//////////////////////////////////////////////////////////////////////////
// Getters
//////////////////////////////////////////////////////////////////////////

int JMP3::playTime() const {
    return m_playTime;
}

int JMP3::playTimeMinutes() {
    return (m_playTime / 1000) / 60;
}

int JMP3::playTimeSeconds() {
    return (m_playTime/1000) % 60;
}
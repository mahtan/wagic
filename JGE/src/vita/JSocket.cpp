// Stub temporaire pour JSocket.cpp PS Vita
// Réseau - optionnel pour Wagic

#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>
#include <string>

#include "../../include/JGE.h"
#include "../../include/JSocket.h"

using std::string;

//////////////////////////////////////////////////////////////////////////
// Constructeurs/Destructeur
//////////////////////////////////////////////////////////////////////////

JSocket::JSocket(){
    // Stub : initialisation réseau PS Vita
    // sceNetInit() pour PS Vita si nécessaire
}

JSocket::JSocket(string ipAddr)
{
    // Stub : construction avec adresse IP
}

JSocket::JSocket(int fd)
{
    // Stub : construction avec descripteur de fichier
}

JSocket::~JSocket(){
    // Stub : destruction
    // sceNetTerm() pour PS Vita si nécessaire
}

//////////////////////////////////////////////////////////////////////////
// Méthodes de connexion
//////////////////////////////////////////////////////////////////////////

void JSocket::Disconnect()
{
    // Stub : déconnexion
}

JSocket* JSocket::Accept()
{
    // Stub : acceptation connexion
    return NULL;
}

//////////////////////////////////////////////////////////////////////////
// Méthodes de communication
//////////////////////////////////////////////////////////////////////////

int JSocket::Read(char* buff, int size)
{
    // Stub : lecture données
    return 0;
}

int JSocket::Write(char* buff, int size)
{
    // Stub : écriture données
    return 0;
}

//////////////////////////////////////////////////////////////////////////
// Méthodes utilitaires (stubs vides)
//////////////////////////////////////////////////////////////////////////

int JSocket::make_socket(uint16_t port)
{
    // Stub : création socket
    return -1;
}

void JSocket::readWrite(int val){
    // Stub : lecture/écriture
}

int JSocket::start_client(const char *szIpAddr){
    // Stub : démarrage client
    return 0;
}

int JSocket::start_server(const char *szIpAddr)
{
    // Stub : démarrage serveur
    return 0;
}
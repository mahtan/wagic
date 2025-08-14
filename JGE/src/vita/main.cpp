#include <psp2/kernel/processmgr.h>
#include <psp2/ctrl.h>
#include <psp2/rtc.h>
#include <psp2/power.h>
#include <vita2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../include/JGE.h"
#include "../../include/JApp.h"
#include "../../include/JGameLauncher.h"
#include "../../include/JRenderer.h"
#include "../../include/JLogger.h"

#ifndef JGEApp_Title
#define JGEApp_Title "Wagic PSVita"
#endif

// Variables globales PS Vita
bool done = false;
JApp *game = NULL;
JGE *g_engine = NULL;
u64 gTickFrequency = 1;

//------------------------------------------------------------------------------------------------
// Exit callback PS Vita
int exit_callback(int arg1, int arg2, void *common)
{
    if (g_engine != NULL)
        g_engine->End();
    sceKernelExitProcess(0);
    return 0;
}

//------------------------------------------------------------------------------------------------
// Power Callback PS Vita
int power_callback(int notifyId, int notifyCount, int powerInfo, void *common)
{
    if (powerInfo & SCE_POWER_CB_SUSPENDING)
    {
        // En cours de suspension
        if (g_engine != NULL) 
            g_engine->Pause();
    }
    else if (powerInfo & SCE_POWER_CB_RESUME_COMPLETE)
    {
        // Reprise terminée
        sceKernelDelayThread(1500000);
        if (g_engine != NULL)
            g_engine->Resume();
    }
    return 0;
}

//------------------------------------------------------------------------------------------------
// Thread de callbacks PS Vita
int CallbackThread(SceSize args, void *argp)
{
    int cbid;

    // Callback de sortie
    cbid = sceKernelCreateCallback("Exit Callback", 0, exit_callback, NULL);
    
    // Callback d'alimentation
    cbid = sceKernelCreateCallback("Power Callback", 0, power_callback, NULL);
    scePowerRegisterCallback(cbid);

    sceKernelSleepThreadCB();
    return 0;
}

//------------------------------------------------------------------------------------------------
// Configuration des callbacks
int SetupCallbacks(void)
{
    int thid = 0;
    thid = sceKernelCreateThread("update_thread", CallbackThread, 0x10000100, 0x10000, 0, 0, NULL);
    if (thid >= 0) 
        sceKernelStartThread(thid, 0, 0);
    return thid;
}

//------------------------------------------------------------------------------------------------
// Mapping des touches PS Vita vers JGE
static const struct { 
    unsigned int vitaKey; 
    JButton jgeButton; 
} gDefaultBindings[] = {
    { SCE_CTRL_START,    JGE_BTN_MENU },
    { SCE_CTRL_SELECT,   JGE_BTN_CTRL },
    { SCE_CTRL_RIGHT,    JGE_BTN_RIGHT },
    { SCE_CTRL_LEFT,     JGE_BTN_LEFT },
    { SCE_CTRL_UP,       JGE_BTN_UP },
    { SCE_CTRL_DOWN,     JGE_BTN_DOWN },
    { SCE_CTRL_CIRCLE,   JGE_BTN_OK },
    { SCE_CTRL_TRIANGLE, JGE_BTN_CANCEL },
    { SCE_CTRL_SQUARE,   JGE_BTN_PRI },
    { SCE_CTRL_CROSS,    JGE_BTN_SEC },
    { SCE_CTRL_LTRIGGER, JGE_BTN_PREV },
    { SCE_CTRL_RTRIGGER, JGE_BTN_NEXT }
};

void JGECreateDefaultBindings()
{
    for (signed int i = sizeof(gDefaultBindings)/sizeof(gDefaultBindings[0]) - 1; i >= 0; --i)
        g_engine->BindKey(gDefaultBindings[i].vitaKey, gDefaultBindings[i].jgeButton);
}

//------------------------------------------------------------------------------------------------
// Fonction pour obtenir le temps en millisecondes
int JGEGetTime()
{
    SceRtcTick curr;
    sceRtcGetCurrentTick(&curr);
    return (int)((curr.tick * 1000) / gTickFrequency);
}

//------------------------------------------------------------------------------------------------
// Fonctions pour les sticks analogiques
static SceCtrlData gCtrlPad;

u8 JGEGetAnalogX() { return gCtrlPad.lx; }
u8 JGEGetAnalogY() { return gCtrlPad.ly; }

//------------------------------------------------------------------------------------------------
// Boucle principale
void Run()
{
    SceRtcTick lastTime, curr;
    u32 oldButtons = 0;
    
    sceRtcGetCurrentTick(&lastTime);
    
    while (!done)
    {
        // Calcul du delta time
        sceRtcGetCurrentTick(&curr);
        float dt = (curr.tick - lastTime.tick) / (float)gTickFrequency;
        g_engine->SetDelta(dt);
        
        // Lecture des contrôles
        sceCtrlPeekBufferPositive(0, &gCtrlPad, 1);
        
        // Gestion des inputs
        for (signed int i = sizeof(gDefaultBindings)/sizeof(gDefaultBindings[0]) - 1; i >= 0; --i)
        {
            if (gCtrlPad.buttons & gDefaultBindings[i].vitaKey)
            {
                if (!(oldButtons & gDefaultBindings[i].vitaKey))
                    g_engine->HoldKey(gDefaultBindings[i].vitaKey);
            }
            else
            {
                if (oldButtons & gDefaultBindings[i].vitaKey)
                    g_engine->ReleaseKey(gDefaultBindings[i].vitaKey);
            }
        }
        oldButtons = gCtrlPad.buttons;
        
        // Update et rendu
        g_engine->Update(dt);
        g_engine->Render();
        
        lastTime = curr;
    }
}

//------------------------------------------------------------------------------------------------
// Point d'entrée principal
int main(int argc, char *argv[])
{
    // Initialisation vita2d
    vita2d_init();
    vita2d_set_clear_color(RGBA8(0x00, 0x00, 0x00, 0xFF));
    
    printf("JGE: Loading Wagic on PS Vita...\n");
    
    // Configuration des callbacks
    SetupCallbacks();
    
    // Initialisation de la fréquence du timer
    gTickFrequency = sceRtcGetTickResolution();
    
    // Initialisation de JGE
    g_engine = JGE::GetInstance();
    g_engine->SetARGV(argc, argv);
    JGECreateDefaultBindings();
    
    // Création du lanceur de jeu
    JGameLauncher* launcher = new JGameLauncher();
    
    u32 flags = launcher->GetInitFlags();
    if ((flags & JINIT_FLAG_ENABLE3D) != 0)
        JRenderer::Set3DFlag(true);
    
    // Création et lancement du jeu
    game = launcher->GetGameApp();
    game->Create();
    
    g_engine->SetApp(game);
    
    // Boucle principale
    Run();
    
    // Nettoyage
    game->Destroy();
    delete game;
    game = NULL;
    
    g_engine->SetApp(NULL);
    delete launcher;
    
    JGE::Destroy();
    g_engine = NULL;
    
    // Fermeture vita2d
    vita2d_fini();
    
    sceKernelExitProcess(0);
    return 0;
}
//-------------------------------------------------------------------------------------
//
// JGE is a hardware accelerated 2D game SDK for PSP/Windows.
// PS Vita port using vita2d library
//
// Licensed under the BSD license, see LICENSE in JGE root for details.
//
// Copyright (c) 2007 James Hui (a.k.a. Dr.Watson) <jhkhui@gmail.com>
// PS Vita port (c) 2024
//
//-------------------------------------------------------------------------------------

#include <vita2d.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/display.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "../../include/JGE.h"
#include "../../include/JRenderer.h"
#include "../../include/JFileSystem.h"

// Constantes d'écran PS Vita
#define VITA_SCREEN_WIDTH 960
#define VITA_SCREEN_HEIGHT 544

// Variables statiques pour vita2d
static vita2d_texture* mCurrentTexture = NULL;
static float mCurrentRotation = 0.0f;
static float mCurrentScaleX = 1.0f;
static float mCurrentScaleY = 1.0f;

//////////////////////////////////////////////////////////////////////////
// JQuad Implementation
//////////////////////////////////////////////////////////////////////////

JQuad::JQuad(JTexture *tex, float x, float y, float width, float height)
    : mTex(tex), mX(x), mY(y), mWidth(width), mHeight(height)
{
    mHotSpotX = 0.0f;
    mHotSpotY = 0.0f;
    mBlend = DEFAULT_BLEND;
    for (int i = 0; i < 4; i++)
        mColor[i] = ARGB(255, 255, 255, 255);
    
    mHFlipped = false;
    mVFlipped = false;
}

void JQuad::GetTextureRect(float *x, float *y, float *w, float *h)
{
    *x = mX; 
    *y = mY; 
    *w = mWidth; 
    *h = mHeight;
}

void JQuad::SetTextureRect(float x, float y, float w, float h)
{
    mX = x; 
    mY = y; 
    mWidth = w; 
    mHeight = h;
}

void JQuad::SetColor(PIXEL_TYPE color)
{
    for (int i = 0; i < 4; i++)
        mColor[i] = color;
}

void JQuad::SetHotSpot(float x, float y)
{
    mHotSpotX = x;
    mHotSpotY = y;
}

//////////////////////////////////////////////////////////////////////////
// JTexture Implementation
//////////////////////////////////////////////////////////////////////////

JTexture::JTexture()
{
    mBits = NULL;
    mInVideoRAM = false;
    mTextureFormat = TEX_TYPE_8888;
    mVitaTexture = NULL;
}

JTexture::~JTexture()
{
    if (mVitaTexture)
    {
        vita2d_free_texture((vita2d_texture*)mVitaTexture);
        mVitaTexture = NULL;
    }
    
    if (mBits)
    {
        free(mBits);
        mBits = NULL;
    }
}

void JTexture::UpdateBits(int x, int y, int width, int height, PIXEL_TYPE* bits)
{
    // Pour PS Vita, on devrait recréer la texture ou utiliser un framebuffer
    // Pour l'instant, stub simple
    if (!mBits || !bits) return;
    
    // Copie directe des pixels (sans swizzling pour Vita)
    for (int j = 0; j < height; j++)
    {
        for (int i = 0; i < width; i++)
        {
            int srcIdx = j * width + i;
            int dstIdx = (y + j) * mTexWidth + (x + i);
            if (dstIdx < mTexWidth * mTexHeight)
            {
                ((PIXEL_TYPE*)mBits)[dstIdx] = bits[srcIdx];
            }
        }
    }
}

//////////////////////////////////////////////////////////////////////////
// JRenderer Implementation
//////////////////////////////////////////////////////////////////////////

JRenderer* JRenderer::mInstance = NULL;
bool JRenderer::m3DEnabled = false;

void JRenderer::Set3DFlag(bool flag) 
{ 
    m3DEnabled = flag; 
}

JRenderer* JRenderer::GetInstance()
{
    if (mInstance == NULL)
    {
        mInstance = new JRenderer();
        mInstance->InitRenderer();
    }
    return mInstance;
}

void JRenderer::Destroy()
{
    if (mInstance)
    {
        mInstance->DestroyRenderer();
        delete mInstance;
        mInstance = NULL;
    }
}

JRenderer::JRenderer()
{
    mActualWidth = VITA_SCREEN_WIDTH;
    mActualHeight = VITA_SCREEN_HEIGHT;
}

JRenderer::~JRenderer()
{
}

void JRenderer::InitRenderer()
{
    // Initialisation déjà faite dans main.cpp avec vita2d_init()
    mCurrentRenderMode = MODE_2D;
    
#ifdef USING_MATH_TABLE
    for (int i = 0; i < 360; i++)
    {
        mSinTable[i] = sinf(i * DEG2RAD);
        mCosTable[i] = cosf(i * DEG2RAD);
    }
#endif
    
    mCurrTexBlendSrc = BLEND_SRC_ALPHA;
    mCurrTexBlendDest = BLEND_ONE_MINUS_SRC_ALPHA;
    
    mSwizzle = 0;  // Pas de swizzling sur Vita
    mVsync = true;
    
    mTexCounter = 0;
    mCurrentTex = -1;
    mCurrentBlend = -1;
    mCurrentTextureFormat = TEX_TYPE_8888;
    
    mFOV = 75.0f;
    mImageFilter = NULL;
    mCurrentTextureFilter = TEX_FILTER_LINEAR;
}

void JRenderer::DestroyRenderer()
{
    // Nettoyage fait dans main.cpp avec vita2d_fini()
}

void JRenderer::BeginScene()
{
    vita2d_start_drawing();
    vita2d_clear_screen();
}

void JRenderer::EndScene()
{
    vita2d_end_drawing();
    vita2d_swap_buffers();
}

void JRenderer::ClearScreen(PIXEL_TYPE color)
{
    unsigned int r = (color >> 16) & 0xFF;
    unsigned int g = (color >> 8) & 0xFF;
    unsigned int b = color & 0xFF;
    unsigned int a = (color >> 24) & 0xFF;
    
    vita2d_set_clear_color(RGBA8(r, g, b, a));
    vita2d_clear_screen();
}

void JRenderer::RenderQuad(JQuad* quad, float x, float y, float angle, float xScale, float yScale)
{
    if (!quad || !quad->mTex || !quad->mTex->mVitaTexture) return;
    
    vita2d_texture* tex = (vita2d_texture*)quad->mTex->mVitaTexture;
    
    // Calcul de la position avec hotspot
    float px = x - quad->mHotSpotX * xScale;
    float py = y - quad->mHotSpotY * yScale;
    
    // Extraction de la couleur
    PIXEL_TYPE color = quad->mColor[0];
    unsigned int vitaColor = RGBA8((color >> 16) & 0xFF, 
                                   (color >> 8) & 0xFF,
                                   color & 0xFF,
                                   (color >> 24) & 0xFF);
    
    if (angle != 0.0f)
    {
        // Rendu avec rotation
        vita2d_draw_texture_part_tint_rotate(tex,
            px + quad->mHotSpotX * xScale,
            py + quad->mHotSpotY * yScale,
            quad->mX, quad->mY,
            quad->mWidth, quad->mHeight,
            xScale, yScale,
            angle * DEG2RAD,
            vitaColor);
    }
    else
    {
        // Rendu sans rotation (plus rapide)
        vita2d_draw_texture_part_tint_scale(tex,
            px, py,
            quad->mX, quad->mY,
            quad->mWidth, quad->mHeight,
            xScale, yScale,
            vitaColor);
    }
}

void JRenderer::FillRect(float x, float y, float width, float height, PIXEL_TYPE color)
{
    unsigned int r = (color >> 16) & 0xFF;
    unsigned int g = (color >> 8) & 0xFF;
    unsigned int b = color & 0xFF;
    unsigned int a = (color >> 24) & 0xFF;
    
    vita2d_draw_rectangle(x, y, width, height, RGBA8(r, g, b, a));
}

void JRenderer::DrawLine(float x1, float y1, float x2, float y2, PIXEL_TYPE color)
{
    unsigned int r = (color >> 16) & 0xFF;
    unsigned int g = (color >> 8) & 0xFF;
    unsigned int b = color & 0xFF;
    unsigned int a = (color >> 24) & 0xFF;
    
    vita2d_draw_line(x1, y1, x2, y2, RGBA8(r, g, b, a));
}

void JRenderer::DrawLine(float x1, float y1, float x2, float y2, float lineWidth, PIXEL_TYPE color)
{
    if (lineWidth <= 1.0f)
    {
        DrawLine(x1, y1, x2, y2, color);
        return;
    }
    
    // Approximation d'une ligne épaisse avec des rectangles
    float dx = x2 - x1;
    float dy = y2 - y1;
    float length = sqrtf(dx * dx + dy * dy);
    
    if (length < 0.001f) return;
    
    // Vecteur normalisé perpendiculaire
    float perpX = -dy / length * (lineWidth * 0.5f);
    float perpY = dx / length * (lineWidth * 0.5f);
    
    // 4 points du rectangle
    float vx[4] = {
        x1 + perpX, x1 - perpX, x2 - perpX, x2 + perpX
    };
    float vy[4] = {
        y1 + perpY, y1 - perpY, y2 - perpY, y2 + perpY  
    };
    
    FillPolygon(vx, vy, 4, color);
}

JTexture* JRenderer::LoadTexture(const char* filename, int mode, int textureMode)
{
    if (!filename) return NULL;
    
    JFileSystem* fileSystem = JFileSystem::GetInstance();
    if (!fileSystem->OpenFile(filename)) return NULL;
    
    int size = fileSystem->GetFileSize();
    char* buffer = new char[size];
    fileSystem->ReadFile(buffer, size);
    fileSystem->CloseFile();
    
    vita2d_texture* vitaTex = NULL;
    
    // Charger selon le type de fichier
    if (strstr(filename, ".png") != NULL || strstr(filename, ".PNG") != NULL)
    {
        vitaTex = vita2d_load_PNG_buffer(buffer);
    }
    else if (strstr(filename, ".jpg") != NULL || strstr(filename, ".JPG") != NULL || 
             strstr(filename, ".jpeg") != NULL || strstr(filename, ".JPEG") != NULL)
    {
        vitaTex = vita2d_load_JPEG_buffer(buffer, size);
    }
    else if (strstr(filename, ".bmp") != NULL || strstr(filename, ".BMP") != NULL)
    {
        vitaTex = vita2d_load_BMP_buffer(buffer);
    }
    else
    {
        // Format non reconnu, essayer PNG par défaut
        vitaTex = vita2d_load_PNG_buffer(buffer);
    }
    
    delete[] buffer;
    
    if (!vitaTex) 
    {
        printf("Failed to load texture: %s\n", filename);
        return NULL;
    }
    
    JTexture* tex = new JTexture();
    tex->mVitaTexture = vitaTex;
    tex->mWidth = vita2d_texture_get_width(vitaTex);
    tex->mHeight = vita2d_texture_get_height(vitaTex);
    tex->mTexWidth = tex->mWidth;
    tex->mTexHeight = tex->mHeight;
    tex->mTextureFormat = textureMode;
    tex->mFilter = mCurrentTextureFilter;
    
    // Appliquer le filtre de texture
    if (mCurrentTextureFilter == TEX_FILTER_NEAREST)
    {
        vita2d_texture_set_filters(vitaTex, 
            SCE_GXM_TEXTURE_FILTER_POINT,
            SCE_GXM_TEXTURE_FILTER_POINT);
    }
    else
    {
        vita2d_texture_set_filters(vitaTex,
            SCE_GXM_TEXTURE_FILTER_LINEAR,
            SCE_GXM_TEXTURE_FILTER_LINEAR);
    }
    
    return tex;
}

JTexture* JRenderer::CreateTexture(int width, int height, int mode)
{
    vita2d_texture* vitaTex = vita2d_create_empty_texture(width, height);
    if (!vitaTex) return NULL;
    
    JTexture* tex = new JTexture();
    tex->mVitaTexture = vitaTex;
    tex->mWidth = width;
    tex->mHeight = height;
    tex->mTexWidth = width;
    tex->mTexHeight = height;
    tex->mTextureFormat = mode;
    
    return tex;
}

void JRenderer::BindTexture(JTexture *tex)
{
    if (tex && tex->mVitaTexture)
    {
        mCurrentTexture = (vita2d_texture*)tex->mVitaTexture;
    }
    else
    {
        mCurrentTexture = NULL;
    }
}

void JRenderer::SetTexBlend(int src, int dest)
{
    mCurrTexBlendSrc = src;
    mCurrTexBlendDest = dest;
    
    // Convertir les modes de blend JGE vers Vita
    SceGxmBlendFactor vitaSrc = SCE_GXM_BLEND_FACTOR_SRC_ALPHA;
    SceGxmBlendFactor vitaDest = SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    
    switch(src)
    {
        case BLEND_ZERO: vitaSrc = SCE_GXM_BLEND_FACTOR_ZERO; break;
        case BLEND_ONE: vitaSrc = SCE_GXM_BLEND_FACTOR_ONE; break;
        case BLEND_SRC_COLOR: vitaSrc = SCE_GXM_BLEND_FACTOR_SRC_COLOR; break;
        case BLEND_ONE_MINUS_SRC_COLOR: vitaSrc = SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_COLOR; break;
        case BLEND_SRC_ALPHA: vitaSrc = SCE_GXM_BLEND_FACTOR_SRC_ALPHA; break;
        case BLEND_ONE_MINUS_SRC_ALPHA: vitaSrc = SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; break;
        case BLEND_DST_ALPHA: vitaSrc = SCE_GXM_BLEND_FACTOR_DST_ALPHA; break;
        case BLEND_ONE_MINUS_DST_ALPHA: vitaSrc = SCE_GXM_BLEND_FACTOR_ONE_MINUS_DST_ALPHA; break;
    }
    
    switch(dest)
    {
        case BLEND_ZERO: vitaDest = SCE_GXM_BLEND_FACTOR_ZERO; break;
        case BLEND_ONE: vitaDest = SCE_GXM_BLEND_FACTOR_ONE; break;
        case BLEND_SRC_COLOR: vitaDest = SCE_GXM_BLEND_FACTOR_SRC_COLOR; break;
        case BLEND_ONE_MINUS_SRC_COLOR: vitaDest = SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_COLOR; break;
        case BLEND_SRC_ALPHA: vitaDest = SCE_GXM_BLEND_FACTOR_SRC_ALPHA; break;
        case BLEND_ONE_MINUS_SRC_ALPHA: vitaDest = SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; break;
        case BLEND_DST_ALPHA: vitaDest = SCE_GXM_BLEND_FACTOR_DST_ALPHA; break;
        case BLEND_ONE_MINUS_DST_ALPHA: vitaDest = SCE_GXM_BLEND_FACTOR_ONE_MINUS_DST_ALPHA; break;
    }
    
    // Note: vita2d ne permet pas de changer directement les blend modes
    // Il faudrait modifier vita2d ou utiliser directement GXM
}

void JRenderer::SetTexBlendSrc(int src)
{
    mCurrTexBlendSrc = src;
    // Appliquer avec la destination actuelle
    SetTexBlend(src, mCurrTexBlendDest);
}

void JRenderer::SetTexBlendDest(int dest)
{
    mCurrTexBlendDest = dest;
    // Appliquer avec la source actuelle
    SetTexBlend(mCurrTexBlendSrc, dest);
}

void JRenderer::EnableTextureFilter(bool flag)
{
    mCurrentTextureFilter = flag ? TEX_FILTER_LINEAR : TEX_FILTER_NEAREST;
}

// Fonctions 3D (stubs pour l'instant)
void JRenderer::Enable2D() 
{
    mCurrentRenderMode = MODE_2D;
}

void JRenderer::Enable3D() 
{
    mCurrentRenderMode = MODE_3D;
}

void JRenderer::SetClip(int x, int y, int width, int height) 
{
    // vita2d n'a pas de fonction de clipping directe
    // Il faudrait utiliser GXM directement
}

// Variables pour simuler une pile de matrices
static float matrixStack[32][16]; // 32 matrices max
static int matrixStackIndex = 0;
static float currentMatrix[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}; // Matrice identité

void JRenderer::LoadIdentity() 
{
    float identity[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    memcpy(currentMatrix, identity, sizeof(identity));
}

void JRenderer::Translate(float x, float y, float z) 
{
    // Appliquer translation sur la matrice courante
    currentMatrix[12] += x * currentMatrix[0] + y * currentMatrix[4] + z * currentMatrix[8];
    currentMatrix[13] += x * currentMatrix[1] + y * currentMatrix[5] + z * currentMatrix[9];
    currentMatrix[14] += x * currentMatrix[2] + y * currentMatrix[6] + z * currentMatrix[10];
    currentMatrix[15] += x * currentMatrix[3] + y * currentMatrix[7] + z * currentMatrix[11];
}

void JRenderer::RotateX(float angle) 
{
    float c = cosf(angle);
    float s = sinf(angle);
    float temp[16];
    memcpy(temp, currentMatrix, sizeof(temp));
    
    // Appliquer rotation X
    for (int i = 0; i < 4; i++) {
        currentMatrix[4 + i] = temp[4 + i] * c + temp[8 + i] * s;
        currentMatrix[8 + i] = -temp[4 + i] * s + temp[8 + i] * c;
    }
}

void JRenderer::RotateY(float angle) 
{
    float c = cosf(angle);
    float s = sinf(angle);
    float temp[16];
    memcpy(temp, currentMatrix, sizeof(temp));
    
    // Appliquer rotation Y
    for (int i = 0; i < 4; i++) {
        currentMatrix[i] = temp[i] * c - temp[8 + i] * s;
        currentMatrix[8 + i] = temp[i] * s + temp[8 + i] * c;
    }
}

void JRenderer::RotateZ(float angle) 
{
    float c = cosf(angle);
    float s = sinf(angle);
    float temp[16];
    memcpy(temp, currentMatrix, sizeof(temp));
    
    // Appliquer rotation Z
    for (int i = 0; i < 4; i++) {
        currentMatrix[i] = temp[i] * c + temp[4 + i] * s;
        currentMatrix[4 + i] = -temp[i] * s + temp[4 + i] * c;
    }
}

void JRenderer::PushMatrix() 
{
    if (matrixStackIndex < 31) {
        memcpy(matrixStack[matrixStackIndex], currentMatrix, sizeof(currentMatrix));
        matrixStackIndex++;
    }
}

void JRenderer::PopMatrix() 
{
    if (matrixStackIndex > 0) {
        matrixStackIndex--;
        memcpy(currentMatrix, matrixStack[matrixStackIndex], sizeof(currentMatrix));
    }
}

void JRenderer::SetFOV(float fov) { mFOV = fov; }

// Fonctions de dessin géométrique
void JRenderer::DrawRect(float x, float y, float width, float height, PIXEL_TYPE color)
{
    unsigned int r = (color >> 16) & 0xFF;
    unsigned int g = (color >> 8) & 0xFF;
    unsigned int b = color & 0xFF;
    unsigned int a = (color >> 24) & 0xFF;
    
    // Dessiner les 4 lignes du rectangle
    unsigned int vitaColor = RGBA8(r, g, b, a);
    vita2d_draw_line(x, y, x + width, y, vitaColor);
    vita2d_draw_line(x + width, y, x + width, y + height, vitaColor);
    vita2d_draw_line(x + width, y + height, x, y + height, vitaColor);
    vita2d_draw_line(x, y + height, x, y, vitaColor);
}

void JRenderer::FillRect(float x, float y, float width, float height, PIXEL_TYPE* colors)
{
    // Rectangle avec gradient de couleurs
    if (!colors)
    {
        FillRect(x, y, width, height, ARGB(255, 255, 255, 255));
        return;
    }
    
    // Pour l'instant, utiliser la première couleur
    FillRect(x, y, width, height, colors[0]);
}

void JRenderer::FillRect(float x, float y, float width, float height, JColor* color)
{
    if (!color)
    {
        FillRect(x, y, width, height, ARGB(255, 255, 255, 255));
        return;
    }
    
    // Convertir JColor vers PIXEL_TYPE
    PIXEL_TYPE pixelColor = ARGB(color->a, color->r, color->g, color->b);
    FillRect(x, y, width, height, pixelColor);
}

void JRenderer::Plot(float x, float y, PIXEL_TYPE color)
{
    unsigned int r = (color >> 16) & 0xFF;
    unsigned int g = (color >> 8) & 0xFF;
    unsigned int b = color & 0xFF;
    unsigned int a = (color >> 24) & 0xFF;
    
    vita2d_draw_pixel(x, y, RGBA8(r, g, b, a));
}

void JRenderer::FillCircle(float x, float y, float radius, PIXEL_TYPE color)
{
    unsigned int r = (color >> 16) & 0xFF;
    unsigned int g = (color >> 8) & 0xFF;
    unsigned int b = color & 0xFF;
    unsigned int a = (color >> 24) & 0xFF;
    
    vita2d_draw_fill_circle(x, y, radius, RGBA8(r, g, b, a));
}

void JRenderer::DrawCircle(float x, float y, float radius, PIXEL_TYPE color)
{
    unsigned int r = (color >> 16) & 0xFF;
    unsigned int g = (color >> 8) & 0xFF;
    unsigned int b = color & 0xFF;
    unsigned int a = (color >> 24) & 0xFF;
    
    // vita2d n'a pas de fonction pour dessiner un cercle vide
    // On peut approximer avec des lignes
    const int segments = 32;
    float angleStep = 2.0f * M_PI / segments;
    unsigned int vitaColor = RGBA8(r, g, b, a);
    
    for (int i = 0; i < segments; i++)
    {
        float angle1 = i * angleStep;
        float angle2 = (i + 1) * angleStep;
        
        float x1 = x + radius * cosf(angle1);
        float y1 = y + radius * sinf(angle1);
        float x2 = x + radius * cosf(angle2);
        float y2 = y + radius * sinf(angle2);
        
        vita2d_draw_line(x1, y1, x2, y2, vitaColor);
    }
}

void JRenderer::FillPolygon(float* vx, float* vy, int count, PIXEL_TYPE color)
{
    if (count < 3) return;
    
    unsigned int r = (color >> 16) & 0xFF;
    unsigned int g = (color >> 8) & 0xFF;
    unsigned int b = color & 0xFF;
    unsigned int a = (color >> 24) & 0xFF;
    unsigned int vitaColor = RGBA8(r, g, b, a);
    
    // Triangulation simple (fan)
    for (int i = 1; i < count - 1; i++)
    {
        // Dessiner un triangle rempli (approximation avec des lignes)
        // vita2d n'a pas de fonction native pour les triangles remplis
        // On pourrait utiliser GXM directement pour ça
        vita2d_draw_line(vx[0], vy[0], vx[i], vy[i], vitaColor);
        vita2d_draw_line(vx[i], vy[i], vx[i+1], vy[i+1], vitaColor);
        vita2d_draw_line(vx[i+1], vy[i+1], vx[0], vy[0], vitaColor);
    }
}

void JRenderer::DrawPolygon(float* vx, float* vy, int count, PIXEL_TYPE color)
{
    if (count < 2) return;
    
    unsigned int r = (color >> 16) & 0xFF;
    unsigned int g = (color >> 8) & 0xFF;
    unsigned int b = color & 0xFF;
    unsigned int a = (color >> 24) & 0xFF;
    unsigned int vitaColor = RGBA8(r, g, b, a);
    
    for (int i = 0; i < count - 1; i++)
    {
        vita2d_draw_line(vx[i], vy[i], vx[i+1], vy[i+1], vitaColor);
    }
    // Fermer le polygone
    vita2d_draw_line(vx[count-1], vy[count-1], vx[0], vy[0], vitaColor);
}

void JRenderer::DrawPolygon(float x, float y, float size, int count, float startingAngle, PIXEL_TYPE color)
{
    if (count < 3) return;
    
    float* vx = new float[count];
    float* vy = new float[count];
    
    float angleStep = 2.0f * M_PI / count;
    for (int i = 0; i < count; i++)
    {
        float angle = startingAngle + i * angleStep;
        vx[i] = x + size * cosf(angle);
        vy[i] = y + size * sinf(angle);
    }
    
    DrawPolygon(vx, vy, count, color);
    
    delete[] vx;
    delete[] vy;
}

void JRenderer::FillPolygon(float x, float y, float size, int count, float startingAngle, PIXEL_TYPE color)
{
    if (count < 3) return;
    
    float* vx = new float[count];
    float* vy = new float[count];
    
    float angleStep = 2.0f * M_PI / count;
    for (int i = 0; i < count; i++)
    {
        float angle = startingAngle + i * angleStep;
        vx[i] = x + size * cosf(angle);
        vy[i] = y + size * sinf(angle);
    }
    
    FillPolygon(vx, vy, count, color);
    
    delete[] vx;
    delete[] vy;
}

void JRenderer::PlotArray(float* x, float* y, int count, PIXEL_TYPE color)
{
    if (count <= 0) return;
    
    unsigned int r = (color >> 16) & 0xFF;
    unsigned int g = (color >> 8) & 0xFF;
    unsigned int b = color & 0xFF;
    unsigned int a = (color >> 24) & 0xFF;
    unsigned int vitaColor = RGBA8(r, g, b, a);
    
    for (int i = 0; i < count; i++)
    {
        vita2d_draw_pixel(x[i], y[i], vitaColor);
    }
}

void JRenderer::DrawRoundRect(float x, float y, float w, float h, float radius, PIXEL_TYPE color)
{
    if (radius <= 0.0f)
    {
        DrawRect(x, y, w, h, color);
        return;
    }
    
    unsigned int r = (color >> 16) & 0xFF;
    unsigned int g = (color >> 8) & 0xFF;
    unsigned int b = color & 0xFF;
    unsigned int a = (color >> 24) & 0xFF;
    unsigned int vitaColor = RGBA8(r, g, b, a);
    
    // Dessiner les 4 côtés droits
    vita2d_draw_line(x + radius, y, x + w - radius, y, vitaColor);                    // top
    vita2d_draw_line(x + radius, y + h, x + w - radius, y + h, vitaColor);            // bottom
    vita2d_draw_line(x, y + radius, x, y + h - radius, vitaColor);                    // left
    vita2d_draw_line(x + w, y + radius, x + w, y + h - radius, vitaColor);           // right
    
    // Dessiner les 4 coins arrondis (approximation avec des arcs)
    int segments = 8;
    float angleStep = M_PI_2 / segments;
    
    // Coin haut-gauche
    for (int i = 0; i <= segments; i++)
    {
        float angle = M_PI + i * angleStep;
        float px = x + radius + radius * cosf(angle);
        float py = y + radius + radius * sinf(angle);
        if (i > 0)
        {
            float prevAngle = M_PI + (i-1) * angleStep;
            float prevPx = x + radius + radius * cosf(prevAngle);
            float prevPy = y + radius + radius * sinf(prevAngle);
            vita2d_draw_line(prevPx, prevPy, px, py, vitaColor);
        }
    }
    
    // Coin haut-droite
    for (int i = 0; i <= segments; i++)
    {
        float angle = M_PI_2 + i * angleStep;
        float px = x + w - radius + radius * cosf(angle);
        float py = y + radius + radius * sinf(angle);
        if (i > 0)
        {
            float prevAngle = M_PI_2 + (i-1) * angleStep;
            float prevPx = x + w - radius + radius * cosf(prevAngle);
            float prevPy = y + radius + radius * sinf(prevAngle);
            vita2d_draw_line(prevPx, prevPy, px, py, vitaColor);
        }
    }
    
    // Coin bas-droite
    for (int i = 0; i <= segments; i++)
    {
        float angle = 0 + i * angleStep;
        float px = x + w - radius + radius * cosf(angle);
        float py = y + h - radius + radius * sinf(angle);
        if (i > 0)
        {
            float prevAngle = (i-1) * angleStep;
            float prevPx = x + w - radius + radius * cosf(prevAngle);
            float prevPy = y + h - radius + radius * sinf(prevAngle);
            vita2d_draw_line(prevPx, prevPy, px, py, vitaColor);
        }
    }
    
    // Coin bas-gauche
    for (int i = 0; i <= segments; i++)
    {
        float angle = -M_PI_2 + i * angleStep;
        float px = x + radius + radius * cosf(angle);
        float py = y + h - radius + radius * sinf(angle);
        if (i > 0)
        {
            float prevAngle = -M_PI_2 + (i-1) * angleStep;
            float prevPx = x + radius + radius * cosf(prevAngle);
            float prevPy = y + h - radius + radius * sinf(prevAngle);
            vita2d_draw_line(prevPx, prevPy, px, py, vitaColor);
        }
    }
}

void JRenderer::FillRoundRect(float x, float y, float w, float h, float radius, PIXEL_TYPE color)
{
    if (radius <= 0.0f)
    {
        FillRect(x, y, w, h, color);
        return;
    }
    
    unsigned int r = (color >> 16) & 0xFF;
    unsigned int g = (color >> 8) & 0xFF;
    unsigned int b = color & 0xFF;
    unsigned int a = (color >> 24) & 0xFF;
    unsigned int vitaColor = RGBA8(r, g, b, a);
    
    // Rectangle principal au centre
    vita2d_draw_rectangle(x + radius, y, w - 2 * radius, h, vitaColor);
    
    // Rectangles gauche et droite
    vita2d_draw_rectangle(x, y + radius, radius, h - 2 * radius, vitaColor);
    vita2d_draw_rectangle(x + w - radius, y + radius, radius, h - 2 * radius, vitaColor);
    
    // Dessiner les 4 coins arrondis remplis
    int segments = 16;
    
    // Coin haut-gauche
    vita2d_draw_fill_circle(x + radius, y + radius, radius, vitaColor);
    
    // Coin haut-droite  
    vita2d_draw_fill_circle(x + w - radius, y + radius, radius, vitaColor);
    
    // Coin bas-droite
    vita2d_draw_fill_circle(x + w - radius, y + h - radius, radius, vitaColor);
    
    // Coin bas-gauche
    vita2d_draw_fill_circle(x + radius, y + h - radius, radius, vitaColor);
    
    // Masquer les parties qui dépassent (approximation simpliste)
    // Rectangle principal pour couvrir tout
    vita2d_draw_rectangle(x, y + radius, w, h - 2 * radius, vitaColor);
    vita2d_draw_rectangle(x + radius, y, w - 2 * radius, radius, vitaColor);
    vita2d_draw_rectangle(x + radius, y + h - radius, w - 2 * radius, radius, vitaColor);
}

// Autres fonctions de rendu
void JRenderer::RenderQuad(JQuad* quad, VertexColor* points)
{
    // Version avec couleurs par vertex
    // vita2d ne supporte pas directement ça, utiliser la couleur moyenne
    if (!quad || !points) return;
    
    PIXEL_TYPE avgColor = points[0].color;
    quad->SetColor(avgColor);
    
    // Calculer la transformation depuis les points
    float x = points[0].x;
    float y = points[0].y;
    
    RenderQuad(quad, x, y, 0.0f, 1.0f, 1.0f);
}

void JRenderer::RenderTriangles(JTexture* texture, Vertex3D *vertices, int start, int count)
{
    if (!vertices || count < 1) return;
    
    // Implémentation basique : rendu des triangles en 2D en ignorant Z
    for (int i = start; i < start + count; i++)
    {
        Vertex3D* v1 = &vertices[i * 3];
        Vertex3D* v2 = &vertices[i * 3 + 1]; 
        Vertex3D* v3 = &vertices[i * 3 + 2];
        
        // Appliquer la transformation de la matrice courante (projection basique)
        float x1 = v1->x, y1 = v1->y;
        float x2 = v2->x, y2 = v2->y;
        float x3 = v3->x, y3 = v3->y;
        
        if (texture && texture->mVitaTexture)
        {
            // Triangle texturé - pas supporté directement par vita2d
            // Pour l'instant, dessiner juste les arêtes
            PIXEL_TYPE color = ARGB(255, 255, 255, 255);
            vita2d_draw_line(x1, y1, x2, y2, color);
            vita2d_draw_line(x2, y2, x3, y3, color);
            vita2d_draw_line(x3, y3, x1, y1, color);
        }
        else
        {
            // Triangle coloré
            PIXEL_TYPE color = ARGB(v1->color>>24&0xFF, v1->color>>16&0xFF, v1->color>>8&0xFF, v1->color&0xFF);
            vita2d_draw_fill_triangle(x1, y1, x2, y2, x3, y3, color);
        }
    }
}

void JRenderer::ScreenShot(const char* filename)
{
    if (!filename) return;
    
    // Implémentation basique de screenshot sur PS Vita
    // vita2d n'expose pas directement le framebuffer, mais on peut essayer
    
    // TODO: Pour une vraie implémentation, il faudrait :
    // 1. Utiliser sceDisplayGetFrameBuf() pour obtenir le framebuffer
    // 2. Convertir les données BGRA vers un format d'image  
    // 3. Sauvegarder en PNG avec une lib comme stb_image_write
    
    // Pour l'instant, stub qui ne fait rien
    printf("ScreenShot demandé: %s (non implémenté)\n", filename);
}

void JRenderer::EnableVSync(bool flag)
{
    mVsync = flag;
    // vita2d utilise toujours vsync
}

void JRenderer::SetImageFilter(JImageFilter* imageFilter)
{
    mImageFilter = imageFilter;
}

JTexture* JRenderer::LoadJPG(const char* filename, int mode, int textureMode)
{
    if (!filename) return NULL;
    
    JFileSystem* fileSystem = JFileSystem::GetInstance();
    if (!fileSystem->OpenFile(filename)) return NULL;
    
    int size = fileSystem->GetFileSize();
    char* buffer = new char[size];
    fileSystem->ReadFile(buffer, size);
    fileSystem->CloseFile();
    
    vita2d_texture* vitaTex = vita2d_load_JPEG_buffer(buffer, size);
    delete[] buffer;
    
    if (!vitaTex) 
    {
        printf("Failed to load JPG texture: %s\n", filename);
        return NULL;
    }
    
    JTexture* tex = new JTexture();
    tex->mVitaTexture = vitaTex;
    tex->mWidth = vita2d_texture_get_width(vitaTex);
    tex->mHeight = vita2d_texture_get_height(vitaTex);
    tex->mTexWidth = tex->mWidth;
    tex->mTexHeight = tex->mHeight;
    tex->mTextureFormat = textureMode;
    tex->mFilter = mCurrentTextureFilter;
    
    if (mCurrentTextureFilter == TEX_FILTER_NEAREST)
    {
        vita2d_texture_set_filters(vitaTex, 
            SCE_GXM_TEXTURE_FILTER_POINT,
            SCE_GXM_TEXTURE_FILTER_POINT);
    }
    else
    {
        vita2d_texture_set_filters(vitaTex,
            SCE_GXM_TEXTURE_FILTER_LINEAR,
            SCE_GXM_TEXTURE_FILTER_LINEAR);
    }
    
    return tex;
}

JTexture* JRenderer::LoadPNG(const char* filename, int mode, int textureMode)
{
    if (!filename) return NULL;
    
    JFileSystem* fileSystem = JFileSystem::GetInstance();
    if (!fileSystem->OpenFile(filename)) return NULL;
    
    int size = fileSystem->GetFileSize();
    char* buffer = new char[size];
    fileSystem->ReadFile(buffer, size);
    fileSystem->CloseFile();
    
    vita2d_texture* vitaTex = vita2d_load_PNG_buffer(buffer);
    delete[] buffer;
    
    if (!vitaTex) 
    {
        printf("Failed to load PNG texture: %s\n", filename);
        return NULL;
    }
    
    JTexture* tex = new JTexture();
    tex->mVitaTexture = vitaTex;
    tex->mWidth = vita2d_texture_get_width(vitaTex);
    tex->mHeight = vita2d_texture_get_height(vitaTex);
    tex->mTexWidth = tex->mWidth;
    tex->mTexHeight = tex->mHeight;
    tex->mTextureFormat = textureMode;
    tex->mFilter = mCurrentTextureFilter;
    
    if (mCurrentTextureFilter == TEX_FILTER_NEAREST)
    {
        vita2d_texture_set_filters(vitaTex, 
            SCE_GXM_TEXTURE_FILTER_POINT,
            SCE_GXM_TEXTURE_FILTER_POINT);
    }
    else
    {
        vita2d_texture_set_filters(vitaTex,
            SCE_GXM_TEXTURE_FILTER_LINEAR,
            SCE_GXM_TEXTURE_FILTER_LINEAR);
    }
    
    return tex;
}

void JRenderer::DrawPolygon(float* x, float* y, int count, PIXEL_TYPE color)
{
    if (count < 3) return;
    
    // Dessiner les arêtes du polygone
    for (int i = 0; i < count; i++) 
    {
        int next = (i + 1) % count;
        DrawLine(x[i], y[i], x[next], y[next], color);
    }
}

void JRenderer::FillPolygon(float* x, float* y, int count, PIXEL_TYPE color)
{
    if (count < 3) return;
    
    // Implémentation simplifiée : triangulation par éventail depuis le premier point
    for (int i = 1; i < count - 1; i++)
    {
        vita2d_draw_fill_triangle(x[0], y[0], x[i], y[i], x[i+1], y[i+1], color);
    }
}

void JRenderer::DrawPolygon(float x, float y, float size, int count, float startingAngle, PIXEL_TYPE color)
{
    if (count < 3) return;
    
    float* px = new float[count];
    float* py = new float[count];
    
    float angle = startingAngle * DEG2RAD;
    float angleStep = 2.0f * M_PI / count;
    
    for (int i = 0; i < count; i++)
    {
        px[i] = x + size * cosf(angle);
        py[i] = y + size * sinf(angle);
        angle += angleStep;
    }
    
    DrawPolygon(px, py, count, color);
    
    delete[] px;
    delete[] py;
}

void JRenderer::FillPolygon(float x, float y, float size, int count, float startingAngle, PIXEL_TYPE color)
{
    if (count < 3) return;
    
    float* px = new float[count];
    float* py = new float[count];
    
    float angle = startingAngle * DEG2RAD;
    float angleStep = 2.0f * M_PI / count;
    
    for (int i = 0; i < count; i++)
    {
        px[i] = x + size * cosf(angle);
        py[i] = y + size * sinf(angle);
        angle += angleStep;
    }
    
    FillPolygon(px, py, count, color);
    
    delete[] px;
    delete[] py;
}

void JRenderer::TransferTextureToGLContext(JTexture& inTexture)
{
    // Pas nécessaire sur Vita
}

// Fonction helper pour les dimensions de texture PSP
int JRenderer::PixelSize(int textureMode)
{
    switch(textureMode)
    {
        case TEX_TYPE_5650: return 2;
        case TEX_TYPE_5551: return 2;
        case TEX_TYPE_4444: return 2;
        case TEX_TYPE_8888: return 4;
        default: return 4;
    }
}
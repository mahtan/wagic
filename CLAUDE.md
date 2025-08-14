# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Wagic is a C++ game engine for playing Magic: The Gathering against AI opponents. It runs on multiple platforms including PSP, PlayStation Vita, Android, iOS, Windows, macOS, and Linux.

## Build Commands

### PlayStation Vita (current branch: psvita-port)
```bash
# Build JGE engine for Vita
cd JGE && make vita

# Build MTG game (ensure JGE is built first)
cd projects/mtg && make vita

# Create VPK package
vita-make-vpk wagic.vpk wagic.elf
```

### Desktop (Qt)
```bash
# Build with Qt
cd projects/mtg && qmake wagic-qt.pro && make

# Alternative: direct make
cd projects/mtg && make qt
```

### PSP
```bash
# Build JGE engine
cd JGE && make 3xx

# Build MTG game
cd projects/mtg && make 3xx
```

### Debug builds
```bash
# Add debug symbols
make debug
```

## Architecture

### Two-Layer Structure
1. **JGE (James Game Engine)** - `/JGE/`
   - Hardware-accelerated 2D engine
   - Platform abstraction layer
   - Graphics, audio, input, file systems
   - Must be built before MTG project

2. **MTG Game Logic** - `/projects/mtg/`
   - Card game implementation
   - AI players (AIPlayer, AIPlayerBaka)
   - Game states and GUI
   - Rules engine

### Platform-Specific Code
- **Vita**: `/JGE/src/vita/` - Vita2D graphics, audio implementations
- **PSP**: Native PSP SDK integrations
- **Desktop**: Qt-based GUI with OpenGL

### Key Systems
- **Card Database**: Primitives in `Res/sets/primitives/`
- **Card Scripting**: Custom language for MTG rules
- **Resource Management**: ZIP-based filesystem support
- **Test Suite**: Scripted testing in `test/` directory

## Testing

### Test Suite
```bash
# Windows only: Tests are in test/ directory
# Add test filenames to test/_tests.txt
# Run Wagic and select "Test Suite" from menu
```

Test files use scripted format:
- `[INIT]` - Setup game state
- `[DO]` - Execute actions
- `[ASSERT]` - Verify results

## Development Guidelines

### Code Conventions
- C++11 compatible
- Use existing patterns in codebase
- Platform #defines: `PSP`, `VITA`, `LINUX`, `WIN32`
- Precompiled headers for faster builds

### Adding Platform Support
1. Implement platform layer in `/JGE/src/[platform]/`
2. Update Makefiles with platform detection
3. Add platform-specific #defines
4. Test with both JGE and MTG builds

### Card Implementation
- Cards defined in `Res/sets/primitives/*.txt`
- Use existing card scripting language
- Test with Test Suite framework
- Follow MTG rules engine patterns

## Important Files
- `/JGE/Makefile` - Auto-detects PSP/Vita/Linux toolchains
- `/projects/mtg/Makefile` - Main game build
- `/Res/sets/primitives/` - Card definitions
- `/bin/Res/` - Game resources (images, sounds, data)

## Current Development Focus
- PlayStation Vita port (branch: psvita-port)
- VitaSDK integration
- LiveArea assets in `/JGE/sce_sys/`

## PS Vita Port Status

### Completed
- ✅ Main loop and input handling (`main.cpp`)
- ✅ Graphics rendering with vita2d (`JGfx.cpp`)
- ✅ Header definitions and types (`JTypes.h`)
- ✅ Audio system (`JAudio.cpp`) - implémentation complète avec sceAudioOut
- ✅ Sound effects (`JSfx.cpp`) - système JSoundSystem complet
- ✅ MP3 playback (`JMP3.cpp`) - interface complète (décodage stub)
- ✅ Network stubs (`JSocket.cpp`) - non critique pour Wagic

### Implementation Notes
- Graphics: Utilise vita2d pour le rendu 2D
- Audio: Doit utiliser sceAudioOut pour la sortie audio
- Input: Mappé depuis les contrôles PSP vers Vita
- Memory: Pas de VRAM spéciale, utilise la mémoire standard

### Known Issues
- VitaSDK compiler: Problème de dépendance libzstd sur macOS ARM64
- Audio: Implémentation incomplète, nécessite sceAudioOut
- Network: JSocket.cpp non testé sur Vita
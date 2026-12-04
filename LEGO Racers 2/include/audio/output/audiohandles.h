#ifndef LR2_AUDIOHANDLES_H
#define LR2_AUDIOHANDLES_H

// DirectSound's types for the audio code, and the handle types its records
// keep. The retail-matching build uses the DirectSound 8 interfaces, Win32
// file, event and thread handles directly; portable builds reach the same
// calls through the host layer (platform/host/hostaudio.h, hostfile.h,
// hostthread.h; docs/platform-layer.md stage 4), whose handles take the
// pointers' place (same size, so the records keep retail's layout).

#include "portable.h"

#if LR2_PLATFORM_LAYER
#include "platform/host/hostaudio.h"
#include "platform/host/hostfile.h"
#include "platform/host/hostthread.h"

typedef HostAudio* AudioDeviceHandle;
typedef HostAudioBuffer* AudioBufferHandle;
typedef HostAudio3DBuffer* Audio3DBufferHandle;
typedef HostAudioListener* AudioListenerHandle;
typedef HostAudioBuffer AudioBufferObject;
typedef HostFile* AudioFileHandle;
typedef HostEvent* AudioEventHandle;
typedef HostThread* AudioThreadHandle;
// Interfaces the 3D provider and source records keep but never obtain
// (always NULL); only released if set.
typedef void* AudioUnknownHandle;
#else
// Macros, not typedefs: in the retail-matching build these headers must
// not declare anything new. VC6's code for some units that include
// audioservice.h (effectexplosions.obj) changed register order when nine
// typedef names were added. The includers have <windows.h> and, where the
// interfaces are used, <dsound.h> through directx8.h.
#define AudioDeviceHandle IDirectSound8*
#define AudioBufferHandle IDirectSoundBuffer*
#define Audio3DBufferHandle IDirectSound3DBuffer*
#define AudioListenerHandle IDirectSound3DListener*
#define AudioBufferObject IDirectSoundBuffer
#define AudioFileHandle HANDLE
#define AudioEventHandle HANDLE
#define AudioThreadHandle HANDLE
#define AudioUnknownHandle IUnknown*
#endif

#endif // LR2_AUDIOHANDLES_H

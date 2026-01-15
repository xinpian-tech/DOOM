/*
 * DOOM Baremetal RISC-V Sound Interface
 *
 * Stub implementation - silent operation.
 * CUSTOMIZE to add audio output for your hardware.
 */

#include "doomdef.h"
#include "doomstat.h"
#include "i_sound.h"
#include "w_wad.h"

/* Sound effect stubs */

void I_InitSound(void)
{
    /* Initialize audio hardware here */
}

void I_ShutdownSound(void)
{
    /* Cleanup audio hardware */
}

void I_SetChannels(void)
{
    /* Set number of audio channels */
}

void I_SetSfxVolume(int volume)
{
    (void)volume;
}

int I_GetSfxLumpNum(sfxinfo_t *sfx)
{
    char namebuf[9];

    sprintf(namebuf, "ds%s", sfx->name);
    return W_GetNumForName(namebuf);
}

int I_StartSound(int id, int vol, int sep, int pitch, int priority)
{
    (void)id;
    (void)vol;
    (void)sep;
    (void)pitch;
    (void)priority;
    return 0;
}

void I_StopSound(int handle)
{
    (void)handle;
}

int I_SoundIsPlaying(int handle)
{
    (void)handle;
    return 0;
}

void I_UpdateSound(void)
{
    /* Mix and update audio buffer */
}

void I_SubmitSound(void)
{
    /* Submit mixed audio to hardware */
}

void I_UpdateSoundParams(int handle, int vol, int sep, int pitch)
{
    (void)handle;
    (void)vol;
    (void)sep;
    (void)pitch;
}

/* Music stubs */

void I_InitMusic(void)
{
    /* Initialize music playback */
}

void I_ShutdownMusic(void)
{
    /* Cleanup music playback */
}

void I_SetMusicVolume(int volume)
{
    (void)volume;
}

void I_PauseSong(int handle)
{
    (void)handle;
}

void I_ResumeSong(int handle)
{
    (void)handle;
}

int I_RegisterSong(void *data)
{
    (void)data;
    return 0;
}

void I_PlaySong(int handle, int looping)
{
    (void)handle;
    (void)looping;
}

void I_StopSong(int handle)
{
    (void)handle;
}

void I_UnRegisterSong(int handle)
{
    (void)handle;
}

int I_QrySongPlaying(int handle)
{
    (void)handle;
    return 0;
}

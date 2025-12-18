// Incomplete implementation of an audio mixer. Search for "REVISIT" to find things
// which are left as incomplete.
// Note: Generates low latency audio on BeagleBone Black; higher latency found on host.
#include "hal/audioMixer.h"
#include "hal/periodTimer.h"
#include <stdio.h>      // for printf, fprintf
#include <stdlib.h>     // for malloc, free, exit
#include <assert.h>     // for assert()
#include <string.h>     // for memset, strcmp, etc.
#include <alsa/asoundlib.h>
#include <stdbool.h>
#include <pthread.h>
#include <limits.h>
#include <alloca.h> // needed for mixer


static snd_pcm_t *handle;

#define DEFAULT_VOLUME 100

#define SAMPLE_RATE 44100
#define NUM_CHANNELS 1
#define SAMPLE_SIZE (sizeof(short)) 			// bytes per sample
// Sample size note: This works for mono files because each sample ("frame') is 1 value.
// If using stereo files then a frame would be two samples.

static unsigned long playbackBufferSize = 0;
static short *playbackBuffer = NULL;

//storage for internal sounds
#define MAX_LOADED_SOUNDS 10
static wavedata_t s_loadedSounds[MAX_LOADED_SOUNDS];
static int s_numSounds = 0;


// Currently active (waiting to be played) sound bites
#define MAX_SOUND_BITES 30
typedef struct {
	// A pointer to a previously allocated sound bite (wavedata_t struct).
	// Note that many different sound-bite slots could share the same pointer
	// (overlapping cymbal crashes, for example)
	wavedata_t *pSound;

	// The offset into the pData of pSound. Indicates how much of the
	// sound has already been played (and hence where to start playing next).
	int location;
} playbackSound_t;
static playbackSound_t soundBites[MAX_SOUND_BITES];

// Playback threading
void* playbackThread(void* arg);
static _Bool stopping = false;
static pthread_t playbackThreadId;
static pthread_mutex_t audioMutex = PTHREAD_MUTEX_INITIALIZER;

static int volume = 0;

// Helper to load files cleanly
static void loadSound(char *fileName, int index) {
    #define WAVE_DIR "/mnt/remote/myApps/main-wav-files/" //path to wav files
    char path[256];
    snprintf(path, sizeof(path), "%s%s", WAVE_DIR, fileName);
    AudioMixer_readWaveFileIntoMemory(path, &s_loadedSounds[index]);
}


void AudioMixer_init(void)
{
	AudioMixer_setVolume(DEFAULT_VOLUME);

	// Initialize the currently active sound-bites being played
    for(int i = 0; i < MAX_SOUND_BITES; i++) {
        soundBites[i].pSound = NULL;
        soundBites[i].location = 0;
    }
	loadSound("pipe.wav", 0);
    loadSound("fart.wav", 1);
    loadSound("100059__menegass__gui-drum-snare-soft.wav", 2); // Snare
    
    // Custom Kit
  
	 loadSound("iphone_alarm.wav", 3); 
    loadSound("iphone_alarm_classic.wav", 4);  
    loadSound("dolphin.wav", 5);
    loadSound("discord.wav", 6);
    loadSound("vine.wav", 7);
	loadSound("charlie.wav",8);
    
    s_numSounds = 9;

	// Open the PCM output
	int err = snd_pcm_open(&handle, "default", SND_PCM_STREAM_PLAYBACK, 0);
	if (err < 0) {
		printf("Playback open error: %s\n", snd_strerror(err));
		exit(EXIT_FAILURE);
	}

	// Configure parameters of PCM output
	err = snd_pcm_set_params(handle,
			SND_PCM_FORMAT_S16_LE,
			SND_PCM_ACCESS_RW_INTERLEAVED,
			NUM_CHANNELS,
			SAMPLE_RATE,
			1,			// Allow software resampling
			200000);	// 200ms latency to stop -32 errors
	if (err < 0) {
		printf("Playback open error: %s\n", snd_strerror(err));
		exit(EXIT_FAILURE);
	}

	// Allocate this software's playback buffer to be the same size as the
	// the hardware's playback buffers for efficient data transfers.
	// ..get info on the hardware buffers:
 	unsigned long unusedBufferSize = 0;
	snd_pcm_get_params(handle, &unusedBufferSize, &playbackBufferSize);
	// ..allocate playback buffer:
	playbackBuffer = malloc(playbackBufferSize * sizeof(*playbackBuffer));

	// Launch playback thread:
	pthread_create(&playbackThreadId, NULL, playbackThread, NULL);
}

// [NEW] Helper for external modules to get the sound pointer
wavedata_t* AudioMixer_getSoundPointer(int index) {
    if (index < 0 || index >= s_numSounds) return NULL;
    return &s_loadedSounds[index];
}


// Client code must call AudioMixer_freeWaveFileData to free dynamically allocated data.
void AudioMixer_readWaveFileIntoMemory(char *fileName, wavedata_t *pSound)
{
	assert(pSound);

	// The PCM data in a wave file starts after the header:
	const int PCM_DATA_OFFSET = 44;

	// Open the wave file
	FILE *file = fopen(fileName, "r");
	if (file == NULL) {
		fprintf(stderr, "ERROR: Unable to open file %s.\n", fileName);
		exit(EXIT_FAILURE);
	}

	// Get file size
	fseek(file, 0, SEEK_END);
	int sizeInBytes = ftell(file) - PCM_DATA_OFFSET;
	pSound->numSamples = sizeInBytes / SAMPLE_SIZE;

	// Search to the start of the data in the file
	fseek(file, PCM_DATA_OFFSET, SEEK_SET);

	// Allocate space to hold all PCM data
	pSound->pData = malloc(sizeInBytes);
	if (pSound->pData == 0) {
		fprintf(stderr, "ERROR: Unable to allocate %d bytes for file %s.\n",
				sizeInBytes, fileName);
		exit(EXIT_FAILURE);
	}

	// Read PCM data from wave file into memory
	int samplesRead = fread(pSound->pData, SAMPLE_SIZE, pSound->numSamples, file);
	if (samplesRead != pSound->numSamples) {
		// Warn only, do not exit
		// fprintf(stderr, "AudioMixer: Short read on file %s.\n", fileName);
	}
    fclose(file);
}

void AudioMixer_freeWaveFileData(wavedata_t *pSound)
{
	pSound->numSamples = 0;
	free(pSound->pData);
	pSound->pData = NULL;
}

void AudioMixer_queueSound(wavedata_t *pSound)
{
	// Ensure we are only being asked to play "good" sounds:
	if (!pSound || !pSound->pData) return;

	// Insert the sound by searching for an empty sound bite spot
    pthread_mutex_lock(&audioMutex);
    for (int i = 0; i < MAX_SOUND_BITES; i++) {
        // Search through the soundBites[] array looking for a free slot.
        if (soundBites[i].pSound == NULL) {
            soundBites[i].pSound = pSound;
            soundBites[i].location = 0;
            break; 
        }
    }
    // If no free slot found, we implicitly drop the sound.
    pthread_mutex_unlock(&audioMutex);
}

void AudioMixer_cleanup(void)
{
	printf("Stopping audio...\n");

	// Stop the PCM generation thread
	stopping = true;
	pthread_join(playbackThreadId, NULL);

	// Shutdown the PCM output, allowing any pending sound to play out (drain)
	snd_pcm_drain(handle);
	snd_pcm_close(handle);

	// Free playback buffer
	// (note that any wave files read into wavedata_t records must be freed
	//  in addition to this by calling AudioMixer_freeWaveFileData() on that struct.)
	free(playbackBuffer);
	playbackBuffer = NULL;

    // Free loaded sounds (Added logic)
    for (int i = 0; i < s_numSounds; i++) {
        if (s_loadedSounds[i].pData) {
            free(s_loadedSounds[i].pData);
        }
    }

	printf("Done stopping audio...\n");
	fflush(stdout);
}


int AudioMixer_getVolume()
{
	// Return the cached volume; good enough unless someone is changing
	// the volume through other means and the cached value is out of date.
	return volume;
}

// Function copied from:
// http://stackoverflow.com/questions/6787318/set-alsa-master-volume-from-c-code
// Written by user "trenki".
void AudioMixer_setVolume(int newVolume)
{
	// Ensure volume is reasonable; If so, cache it for later getVolume() calls.
	if (newVolume < 0 || newVolume > AUDIOMIXER_MAX_VOLUME) {
		printf("ERROR: Volume must be between 0 and 100.\n");
		return;
	}
	volume = newVolume;

    long min, max;
    snd_mixer_t *mixerHandle;
    snd_mixer_selem_id_t *sid;
    const char *card = "default";
    //const char *selem_name = "PCM";	// For ZEN cape
    const char *selem_name = "Speaker";	// For USB Audio

    snd_mixer_open(&mixerHandle, 0);
    snd_mixer_attach(mixerHandle, card);
    snd_mixer_selem_register(mixerHandle, NULL, NULL);
    snd_mixer_load(mixerHandle);

    snd_mixer_selem_id_alloca(&sid);
    snd_mixer_selem_id_set_index(sid, 0);
    snd_mixer_selem_id_set_name(sid, selem_name);
    snd_mixer_elem_t* elem = snd_mixer_find_selem(mixerHandle, sid);

	if (elem) {
    // If the element is found, apply the volume
    snd_mixer_selem_get_playback_volume_range(elem, &min, &max);
    snd_mixer_selem_set_playback_volume_all(elem, volume * max / 100);
	} else {
    // If the element is NOT found, print the diagnostic warning
    fprintf(stderr, "\n--- CONFIGURATION WARNING ---\n");
    fprintf(stderr, "Current ALSA element is '%s'.\n", selem_name);
    fprintf(stderr, "VOLUME ADJUSTMENTS WILL FAIL IF NOT USING CORRECT ELEMENT.\n");
    fprintf(stderr, "uncomment selem_name for YOUR element in audioMixer.c, around line 250\n");
    fprintf(stderr, "-----------------------------\n\n");
}

    snd_mixer_close(mixerHandle);
}


// Fill the buff array with new PCM values to output.
//    buff: buffer to fill with new PCM data from sound bites.
//    size: the number of *values* to store into buff
static void fillPlaybackBuffer(short *buff, int size)
{
    //Wipe the buff to all 0's to clear any previous PCM data.
    memset(buff, 0, size * sizeof(short));

    pthread_mutex_lock(&audioMutex);

    //Loop through each slot in soundBites[]
    for (int i = 0; i < MAX_SOUND_BITES; i++) {
        // If the sound bite slot is unused, do nothing for this slot.
        if (soundBites[i].pSound != NULL) {
            wavedata_t *pWav = soundBites[i].pSound;
            int loc = soundBites[i].location;

            for (int j = 0; j < size; j++) {
                // Check if we have now played back the entire sample
                if (loc >= pWav->numSamples) {
                    soundBites[i].pSound = NULL; // Free the slot
                    break;
                }

                // Add this sound bite's data to the play-back buffer
                int currentSample = (int)buff[j] + (int)pWav->pData[loc];

                // Clipping handling (signed shorts between SHRT_MIN and SHRT_MAX)
                if (currentSample > SHRT_MAX) currentSample = SHRT_MAX;
                if (currentSample < SHRT_MIN) currentSample = SHRT_MIN;
                
                buff[j] = (short)currentSample;
                loc++;
            }
            
            // Record that this portion of the sound bite has been played back
            if (soundBites[i].pSound != NULL) {
                soundBites[i].location = loc;
            }
        }
    }
    pthread_mutex_unlock(&audioMutex);
}


void* playbackThread(void* _arg)
{
    (void)_arg; // Silence warning
	while (!stopping) {
		// Mark the audio buffer fill event for timing statistics
		Period_markEvent(PERIOD_EVENT_MARK_SECOND);
		
		// Generate next block of audio
		fillPlaybackBuffer(playbackBuffer, playbackBufferSize);

		// Output the audio
		snd_pcm_sframes_t frames = snd_pcm_writei(handle,
				playbackBuffer, playbackBufferSize);

		// Check for (and handle) possible error conditions on output
		if (frames < 0) {
			// fprintf(stderr, "AudioMixer: writei() returned %li\n", frames);
			frames = snd_pcm_recover(handle, frames, 1);
		}
		if (frames < 0) {
			fprintf(stderr, "ERROR: Failed writing audio with snd_pcm_writei(): %li\n",
					frames);
			exit(EXIT_FAILURE);
		}
        // Fixed signed/unsigned comparison
		if (frames > 0 && (unsigned long)frames < playbackBufferSize) {
			// printf("Short write (expected %li, wrote %li)\n", playbackBufferSize, frames);
		}
	}

	return NULL;
}

void AudioMixer_stopAllSounds(void)
{
    pthread_mutex_lock(&audioMutex);
    for (int i = 0; i < MAX_SOUND_BITES; i++) {
        // setting pSound to NULL effectively removes it from the mixer
        soundBites[i].pSound = NULL;
        soundBites[i].location = 0;
    }
    pthread_mutex_unlock(&audioMutex);
}
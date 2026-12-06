void sound_init(unsigned char tv); // TV_PAL or TV_NTSC, for the drone's pitch
void sound_cycle(void);            // off -> rain -> drone -> off
const char *sound_name(void);      // "rain", "drone", or "" when off
void sound_tick(void);             // once per rain tick
void sound_off(void);              // silence everything, for the exit

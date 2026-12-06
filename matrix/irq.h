extern void cdecl irq_install(void);
extern void cdecl irq_remove(void);

extern volatile unsigned char frames;   // incremented by the IRQ once per frame
extern unsigned char d018_main;         // $d018 value for the rain
extern unsigned char status_on;         // non-zero: show the status row
extern unsigned char ntsc;              // non-zero: drop every 6th frame from the count

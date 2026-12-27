#ifndef LT_GSPACE_H
#define LT_GSPACE_H
void gs_init(const float *sin4096);
void gs_set(float d, float r, float bpm, int echo, int room);
void gs_rooms(float size, float tail, float level);
void gs_ms(float bpm);
void gs_settle(void);
void gs_empty(int echo, int room);
void gs_echo(const float *e, float *l, float *r);
float gs_emix(void);
void gs_room(float *v, float *l, float *r);
void gs_tail(float *t);
#endif

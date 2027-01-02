#ifndef GAME_H
#define GAME_H
enum { B_CROSS=1,B_CIRCLE=2,B_SQUARE=4,B_TRI=8,B_L=16,B_R=32,B_START=64,B_SELECT=128,B_UP=256,B_DOWN=512,B_LEFT=1024,B_RIGHT=2048 };
typedef struct { float lx, ly; unsigned held, pressed; float rx, ry; int rs; } Pad;
void game_init(void);
void game_open_menu(void);
void game_frame(const Pad*p, float dt);
/* test hooks (host harness) */
void game_debug_teleport(float tx,float ty,float yaw);
void game_debug_get_position(float *x,float *z);
void game_debug_enter_car(void);
void game_debug_host_car_at(float tx,float ty,float yaw);
#ifdef HOSTDBG
int game_debug_traffic_audit(void);
int game_debug_terrain_attitude_audit(void);
int game_debug_traffic_spawn(int target);
int game_debug_traffic_check(void);
int game_debug_car_collision_test(void);
void game_debug_jobs(void);
void game_debug_job_step(void);
#endif
void game_debug_race(void);
void game_debug_train(float back,float off);
int game_debug_sweep(int i);
void game_debug_turn(float yaw);
void game_debug_scene(void);
void game_debug_fly(float x,float z,float yaw);
void game_debug_set_time(float hour);
void game_debug_open_trade(void);
void game_debug_open_trade_at(int s);
void game_debug_trade_message(const char*a,const char*b,const char*c);
void game_debug_heat(float h);
int game_debug_cop_status(float*nearest);
#endif

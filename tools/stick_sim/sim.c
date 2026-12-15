#include "nanovna.h"
pixel_t spi_buffer[SPI_BUFFER_SIZE];
uint8_t sweep_mode; uint16_t sweep_points = 101;
float measured[2][SWEEP_POINTS_MAX][2];
uint16_t cal_status = CALSTAT_APPLY;
typeof(config) config;
static freq_t f0 = 7000000, f1 = 7200000;
uint16_t lastsaveid = 0; freq_t cal_frequency0 = 50000, cal_frequency1 = 450000000;
static properties_t slot0 = {50000, 450000000};
const properties_t *get_properties(uint32_t id){return id==0||id==2?&slot0:NULL;}
int caldata_save(uint32_t id){(void)id;return 0;} int caldata_recall(uint32_t id){(void)id;return 0;}
void cal_collect(uint16_t t){(void)t;} void cal_done(void){}
void set_bandwidth(uint16_t b){config._bandwidth=b;} uint32_t get_bandwidth_frequency(uint16_t b){return 8000/(b+1);}
void ui_touch_cal_exec(void){}
bool lcd_is_st7789(void){return false;}
void rtc_set_time(uint32_t dr, uint32_t tr){(void)dr;(void)tr;}
uint16_t props_mode; uint8_t velocity_factor = 66;
freq_t get_sweep_frequency(int t){return t==ST_START?f0:t==ST_SPAN?f1-f0:f1;}
freq_t getFrequency(uint16_t i){return f0 + (uint64_t)(f1-f0)*i/(sweep_points-1);}
void set_sweep_points(uint16_t p){sweep_points=p;}
void set_sweep_frequency(int t, freq_t f){if(t==ST_START)f0=f;else if(t==ST_STOP)f1=f;else f0=f1=f;}
int16_t adc_vbat_read(void){return 3900;}
void lcd_set_rotation(uint8_t r){(void)r;}
void lcd_set_flip(bool f){(void)f;}
int config_save(void){return 0;}
systime_t chVTGetSystemTimeX(void){return 0;}
void chThdSleepMilliseconds(int ms){(void)ms;}
static uint16_t fb[480*480];
#define PW LCD_HEIGHT
#define PH LCD_WIDTH
void lcd_bulk(int x,int y,int w,int h){for(int j=0;j<h;j++)for(int i=0;i<w;i++)fb[(y+j)*PW+x+i]=spi_buffer[j*w+i];}
// printf with %F (SI prefix) support
int plot_printf(char *s, int n, const char *fmt, ...){
  va_list ap; va_start(ap, fmt); char *o=s; char *end=s+n-1; char spec[32];
  for(const char*p=fmt;*p && o<end;p++){
    if(*p!='%'){*o++=*p;continue;}
    const char*q=p+1; while(*q && !strchr("diuFfsqc%",*q))q++;
    int l=q-p+1; memcpy(spec,p,l); spec[l]=0;
    if(*q=='F'){double v=va_arg(ap,double); const char*pre=" kMG"; const char*sm="mun\x1dp"; char c=0;
      double a=fabs(v); if(a>=1000){int k=0;while(a>=1000&&k<3){a/=1000;v/=1000;k++;}c=pre[k];}
      else if(a<1&&a>0){const char*sp="mupn"; int k=-1; const char*u="m\x1dnp"; while(a<1&&k<3){a*=1000;v*=1000;k++;} c=u[k]; (void)sp;}
      (void)sm; o+=snprintf(o,end-o,a>=100?"%.0f%c":a>=10?"%.1f%c":"%.2f%c",v,c?c:' '); if(!c)o--;}
    else if(*q=='f'){double v=va_arg(ap,double); o+=snprintf(o,end-o,spec,v);}
    else if(*q=='s'){o+=snprintf(o,end-o,spec,va_arg(ap,char*));}
    else if(*q=='%'){*o++='%';}
    else {o+=snprintf(o,end-o,spec,va_arg(ap,int));}
    p=q;
  }
  *o=0; va_end(ap); return o-s;
}
// ui.c statics used by stick_ui.c
#define EVT_BUTTON_SINGLE_CLICK 1
#define EVT_BUTTON_DOWN_LONG 4
#define EVT_UP 0x10
#define EVT_DOWN 0x20
#define BUTTON_PUSH 2
#define BUTTON_DOUBLE_TICKS 250
#define BUTTON_DOWN_LONG_TICKS 500
#define EVT_TOUCH_DOWN 1
#define EVT_TOUCH_PRESSED 2
#define EVT_TOUCH_RELEASED 3
#define OP_LEVER 1
#define OP_TOUCH 2
#define OP_NONE 0
#define MS2ST(x) (x)
static int16_t last_touch_x, last_touch_y;
static uint16_t last_button; static systime_t last_button_down_ticks; static uint8_t operation_requested;
static uint16_t get_buttons(void){return 0;}
static uint16_t btn_check(void){return 0;}
static uint16_t btn_wait_release(void){return 0;}
static int touch_check(void){return EVT_TOUCH_RELEASED;}
static void touch_wait_release(void){}
static void touch_position(int*x,int*y){*x=*y=0;}
enum {UI_NORMAL, UI_MENU}; static int ui_mode, menu_current_level, selection;
static const int menu_cal[1];
static void menu_push_submenu(const int*m){(void)m;}
static void ui_mode_menu(void){} static void ui_mode_normal(void){}
static void set_area_size(int w,int h){(void)w;(void)h;}
#define AREA_WIDTH_NORMAL 0
#define AREA_HEIGHT_NORMAL 0
#define REDRAW_ALL 0
static void request_to_redraw(int f){(void)f;} static void draw_all(void){}
#define UI_FUNCTION_CALLBACK(n) void n(uint16_t data)
#include "../../vna_modules/stick_ui.c"

// antenna model: series RLC resonant at fr
static void model(freq_t fr, float r, float q){
  for(int i=0;i<sweep_points;i++){float f=getFrequency(i); float x=r*q*(f/fr-fr/f);
    float zr=r/50, zx=x/50; float dr=(zr+1)*(zr+1)+zx*zx;
    measured[0][i][0]=((zr*zr+zx*zx)-1)/dr; measured[0][i][1]=2*zx/dr;}
}
static void save(const char*name){
  char p[64]; sprintf(p,"%s.ppm",name); FILE*f=fopen(p,"wb"); fprintf(f,"P6 %d %d 255\n",PW,PH);
  for(int i=0;i<PW*PH;i++){uint16_t c=fb[i]; fputc((c>>8)&0xf8,f); fputc((c>>3)&0xfc,f); fputc((c<<3)&0xf8,f);} fclose(f);
}
int main(void){ int tx, ty;
  cal_status = CALSTAT_APPLY;
  for (int th = 1; th < THEME_COUNT; th++) {
    char nm[32]; config._vna_mode = th << THEME_SHIFT; s_theme_apply();
    s_goto(&s_scr_menu); s_render_all(); sprintf(nm, "40_theme%d_menu", th); save(nm);
    ham_band=5; s_goto(&s_scr_ham); model(7096000,57,12); ham_data(); s_render_all(); sprintf(nm, "41_theme%d_ham", th); save(nm);
  }
  config._vna_mode = 1 << THEME_SHIFT; s_theme_apply(); s_draw_fn = splash_draw; s_render_all(); save("00b_splash_bw");
  config._vna_mode = 0; s_theme_apply(); s_draw_fn = splash_draw; s_render_all(); save("00_splash");
  s_goto(&s_scr_menu); s_render_all(); save("01_menu");
  config._reserved[0] = 0x80 | 2; s_tile = 2; s_render_all(); save("01b_menu_fav");
  s_message = "Start: HAM"; s_render_all(); save("01c_menu_fav_msg"); s_message = NULL;
  config._reserved[0] = 0; s_tile = 0;
  config._vna_mode = 1 << VNA_MODE_STICK_LIST;
  for (int pg = 0; pg < P_COUNT; pg++) {char nm[32]; s_page = pg; s_tile = 0; config._reserved[0] = pg == 0 ? (0x80 | 2) : 0; s_render_all(); sprintf(nm, "51_list%d", pg); save(nm);}
  config._vna_mode |= 1 << THEME_SHIFT; s_theme_apply(); s_page = 0; config._reserved[0] = 0x80 | 2; s_render_all(); save("51b_list_bw");
  config._vna_mode = 0; s_theme_apply(); s_page = 0; s_tile = 0; config._reserved[0] = 0;
  s_page=1; s_tile=2; s_dirty=1; s_render_all(); save("02_menu_tools");
  s_page=0; s_tile=0;
  s_goto(&s_scr_single); model(7080000,55,8); sg_data(); s_render_all(); save("03_single_swr");
  sg_page=1; s_render_all(); save("04_single_rx");
  sg_page=2; s_render_all(); save("05_single_lc");
  sg_page=4; s_render_all(); save("06_single_par");
  ham_band=5; s_goto(&s_scr_ham); model(7096000,57,12); ham_data(); s_render_all(); save("07_ham_40m");
  model(6950000,55,12); ham_data(); s_render_all(); save("07b_ham_long_edge");
  model(7030000,55,12); ham_data(); s_render_all(); save("07c_ham_long");
  model(7185000,55,12); ham_data(); s_render_all(); save("07d_ham_short");
  free_set_center_span(10100000,10000000); s_goto(&s_scr_free); model(7096000,57,12); free_data(); s_render_all(); save("08_free");
  s_goto(&s_scr_multi); mu_scanning=1; mu_scan=5; s_render_all(); save("09_multi_scan");
  mu_scanning=0; mu_count=3; mu_band[0]=3; mu_swr100[0]=260; mu_khz[0]=3650;
  mu_band[1]=5; mu_swr100[1]=115; mu_khz[1]=7086; mu_band[2]=12; mu_swr100[2]=142; mu_khz[2]=28600; mu_sel=1; s_render_all(); save("10_multi_result");
  mu_count=0; s_render_all(); save("11_multi_none");
  s_freq_edit("Frequency", 7100000, sg_set_freq); s_render_all(); save("12_freq_edit");
  s_goto(&s_scr_info); s_render_all(); save("13_info");
  free_set_center_span(7100000,1000000); s_goto(&s_scr_bound); model(7096000,57,12); free_data(); s_render_all(); save("14_bound");
  bd_lim=0; free_set_center_span(14175000,2000000); s_goto(&s_scr_bound); model(14175000,80,12); free_data(); s_render_all(); save("15_bound_fail"); bd_lim=1;
  free_set_center_span(7100000,2000000); s_goto(&s_scr_rx); model(7096000,57,12); free_data(); s_render_all(); save("16_rx");
  s_goto(&s_scr_rloss); model(7096000,57,12); free_data(); s_render_all(); save("17_rloss");
  free_set_center_span(7100000,2000000); model(7096000,57,12);
  s_goto(&s_scr_smith); free_data(); s_render_all(); save("19_smith");
  s_goto(&s_scr_s21); for(int i=0;i<sweep_points;i++){float f=getFrequency(i); float d=(f-7.1e6f)/4e5f; float a=0.9f/(1+d*d*d*d); measured[1][i][0]=a; measured[1][i][1]=0;} free_data(); s_render_all(); save("20_s21");
  model(7096000,57,12); s_goto(&s_scr_zabs); free_data(); s_render_all(); save("21_zabs");
  s_goto(&s_scr_phase); free_data(); s_render_all(); save("22_phase");
  free_set_center_span(15000000,30000000); s_goto(&s_scr_closs); for(int i=0;i<sweep_points;i++){float f=getFrequency(i); float g=powf(10,-2*0.03f*sqrtf(f/1e6f)/20); measured[0][i][0]=g; measured[0][i][1]=0;} free_data(); s_render_all(); save("23_closs");
  cb_mode=CB_LEN; s_goto(&s_scr_menu); s_scr=&s_scr_clen; s_draw_fn=cb_draw; cb_state=CS_DONE; cb_fq=4.05e6f; s_render_all(); save("24_clen");
  cb_mode=CB_STUB; s_draw_fn=cb_draw; s_scr=&s_scr_stub; cb_fq=7.02e6f; s_render_all(); save("25_stub");
  cb_mode=CB_IMP; s_draw_fn=cb_draw; s_scr=&s_scr_cimp; cb_z0=51.3f; s_render_all(); save("26_cimp");
  s_goto(&s_scr_cal); cal_status=0; s_render_all(); save("27a_calib_open");
  cw_step=CW_LOAD; s_render_all(); save("27b_calib_load");
  cw_step=CW_THRU; s_render_all(); save("27c_calib_thru");
  cw_step=CW_DONE; cal_status=CALSTAT_THRU; lastsaveid=0; s_render_all(); save("27d_calib_done");
  s_goto(&s_scr_mem); s_render_all(); save("28_memory");
  s_goto(&s_scr_cfg); ls_sel=1; config._reserved[0]=0x80|2; s_render_all(); save("29_config"); ls_sel=CF_DATE; s_render_all(); save("29b_config_date"); config._reserved[0]=0;
  s_goto(&s_scr_dt); s_render_all(); save("29c_datetime");
  s_message="Calibration saved"; s_render_all(); save("30_popup"); s_message=NULL;
  s_page=4; s_tile=0; s_goto(&s_scr_menu); s_render_all(); save("31_menu_setup");
  tc_step=0; s_touch_map(CALIBRATION_OFFSET, CALIBRATION_OFFSET, &tx, &ty); tc_x=tx; tc_y=ty; s_draw_fn=tc_draw; s_render_all(); save("32_touchcal");
  s_draw_fn=NULL; s_message="DFU: reset to exit"; s_render_all(); save("33_dfu"); s_message=NULL;
  cal_status = CALSTAT_APPLY; lastsaveid = 0;
  for (int pg = 0; pg < P_COUNT; pg++) {char nm[32]; s_page=pg; s_tile=0; s_goto(&s_scr_menu); s_render_all(); sprintf(nm,"50_page%d",pg); save(nm);}
  s_page=0;
  s_goto(&s_scr_single); model(7080000,55,8); sg_data(); sg_page=3; s_render_all(); save("06b_single_page4");
  s_goto(&s_scr_tdr); for(int i=0;i<sweep_points;i++){float d=td_dist(i); float v=0.08f*expf(-i*0.8f)+0.85f*expf(-(d-31.5f)*(d-31.5f)/2.0f); measured[0][i][0]=v; measured[0][i][1]=0;} td_data(); s_render_all(); save("18_tdr");
  return 0;
}

#ifndef APP_MAIN_H
#define APP_MAIN_H

int  app_init(const char *data_dir, const char *const *roots, int nroots);
void app_frame(unsigned int buttons);
void app_shutdown(void);

#endif

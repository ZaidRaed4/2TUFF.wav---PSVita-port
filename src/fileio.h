#ifndef FILEIO_H
#define FILEIO_H

unsigned char *file_read_all(const char *path, long *len);
int            file_write_all(const char *path, const void *data, long len);

#endif

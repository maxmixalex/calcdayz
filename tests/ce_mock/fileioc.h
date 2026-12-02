#ifndef CDZ_TEST_FILEIOC_H
#define CDZ_TEST_FILEIOC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
uint8_t ti_Open(const char *, const char *);
void ti_Close(uint8_t);
void ti_Delete(const char *);
uint16_t ti_GetSize(uint8_t);
void *ti_GetDataPtr(uint8_t);
size_t ti_Read(void *, size_t, size_t, uint8_t);
size_t ti_Write(const void *, size_t, size_t, uint8_t);
uint8_t ti_SetArchiveStatus(bool, uint8_t);
int ti_IsArchived(uint8_t);
#endif

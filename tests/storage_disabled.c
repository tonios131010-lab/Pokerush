/* Seul le binaire Boss 10 utilise ce stockage nul à la place du stockage réel. */
#include <stddef.h>
#include "platform/storage.h"

const uint8_t *eadk_storage_read(const char *name, uint32_t *len) {
  (void)name;
  if (len) *len = 0;
  return NULL;
}
bool eadk_storage_write(const char *name, const void *data, uint32_t len) {
  (void)name;
  (void)data;
  (void)len;
  return false;
}
bool storage_info(StorageInfo *info) {
  if (info) *info = (StorageInfo){0};
  return false;
}
bool storage_file(uint16_t i, const char **name, uint32_t *len) {
  (void)i;
  if (name) *name = NULL;
  if (len) *len = 0;
  return false;
}

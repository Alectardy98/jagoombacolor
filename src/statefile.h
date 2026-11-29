#ifndef STATEFILE_H
#define STATEFILE_H
#include "bankstore.h"
/* Uncompressed, Jagoomba-specific files; not mGBA-interchangeable states. */
int statefile_save(const BankIO *storage, const char *title);
int statefile_load(const BankIO *storage, const char *title);
int statefile_save_user(const BankIO *,const char *,unsigned);
int statefile_load_user(const BankIO *,const char *,unsigned);
#endif

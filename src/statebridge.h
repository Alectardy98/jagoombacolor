#ifndef STATEBRIDGE_H
#define STATEBRIDGE_H
#include "bankstore.h"
#define STATEBRIDGE_META_SIZE 268
int statebridge_is_gb_file(const char *filename);
int statebridge_export(const BankIO *state,const BankIO *metadata,const BankIO *config);
int statebridge_prepare(const BankIO *state,const BankIO *metadata,const BankIO *config,const char *filename);
int statebridge_prepare_user(const BankIO *,const BankIO *,const BankIO *,const char *,unsigned);
#endif

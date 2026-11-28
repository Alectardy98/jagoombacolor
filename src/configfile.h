#ifndef CONFIGFILE_H
#define CONFIGFILE_H
#include "bankstore.h"
int configfile_export(const BankIO *io,const char *filename);
int configfile_prepare(const BankIO *io,const char *filename);
#endif

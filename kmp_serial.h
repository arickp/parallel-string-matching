/***********************************************************************
 * File:        kmp_serial.h
 * Author:      Eric Popelka
 ***********************************************************************/

#ifndef _KMP_SERIAL_H
#define _KMP_SERIAL_H

unsigned int *compute_prefix_function(char *);
kmp_result kmp(int, char *, unsigned int *, BOOL);
#endif

/***********************************************************************
 * File:        kmp.h
 * Author:      Eric Popelka
 ***********************************************************************/

#ifndef _KMP_H
#define _KMP_H

unsigned int *compute_prefix_function(char *);
kmp_result kmp(char *, int, char *, unsigned int *, BOOL, int);
#endif

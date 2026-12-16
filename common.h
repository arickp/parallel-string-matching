/***********************************************************************
 * File:        common.h
 * Author:      Eric Popelka
 ***********************************************************************/

#ifndef _COMMON_H
#define _COMMON_H
#include <sys/time.h>

/* Preprocessor directives */
#define AVG_CHARS_PER_LINE       80
#define BUFFER_SIZE              1024
#define ESC                      27
#define MATCHES_INITIAL_CAPACITY 16
#define min(a, b)                a < b ? a : b
#define max(a, b)                a >= b ? a : b

/* Typedefs */
typedef int BOOL;

/* Standard true/false definitions */
#ifndef TRUE
#define TRUE 1
#endif

#ifndef FALSE
#define FALSE 0
#endif

/* Structs */
typedef struct _kmp_match {
    unsigned int lineno, offset, len;
} kmp_match;

typedef struct _kmp_result {
    kmp_match *matches;
    unsigned int *line_offsets;
    size_t line_offsets_capacity, num_lines, num_matches, matches_capacity;
    ssize_t bytes_read;
} kmp_result;

/* Function prototypes */
void clear_kmp_result(kmp_result *);
void *double_capacity(void *, size_t *, size_t);
void *ensure_capacity(void *, size_t *, size_t, size_t);
unsigned int get_file_offset(kmp_match, unsigned int *);
long get_usec_difference(struct timeval, struct timeval);
void print_matches(char *, int, kmp_result);
void print_uint_array(unsigned int *, size_t);
char *strtoupper(const char *);
float usec_to_sec(const long u);
void *xmalloc(size_t);
void *xrealloc(void *, size_t);
#endif

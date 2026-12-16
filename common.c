/***********************************************************************
 * File:        common.c
 * Author:      Eric Popelka
 * Description: Functions used by all programs
 ***********************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <ctype.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/types.h>
#include "common.h"

/* Releases dynamically allocated resources in a kmp_result */
void clear_kmp_result(kmp_result *result) {
    if (result->line_offsets != NULL) {
        free(result->line_offsets);
        result->line_offsets = NULL;
    }

    if (result->matches != NULL) {
        free(result->matches);
        result->matches = NULL;
    }

    result->line_offsets_capacity = result->matches_capacity = 0;
}

/* Doubles the capacity of a dynamically allocated array of
 * items of size 'item_size'. */
void *double_capacity(void *ptr, size_t *capacity, size_t item_size) {
    *capacity *= 2;
    return xrealloc(ptr, item_size * (*capacity));
}

/* Ensures that the capacity of a dynamically allocated array is
 * at least n items. Resizes if necessary.
 */
void *ensure_capacity(void *ptr, size_t *capacity, size_t n, size_t item_size) {
    if (*capacity < n) {
        while (*capacity < n) {
            *capacity *= 2;
        }
        return xrealloc(ptr, item_size * (*capacity));
    } else {
        return ptr;
    }
}

/* Converts a "relative" offset in the form (lineno, offset) to an "absolute"
 * offset given a mapping of line numbers to absolute offsets.
 */
unsigned int get_file_offset(kmp_match relative, unsigned int *line_offsets) {
    return line_offsets[relative.lineno] + relative.offset;
}

/* Returns the difference in microseconds between the timevals lhs and rhs */
long get_usec_difference(struct timeval lhs, struct timeval rhs) {
    long total = 0;
    time_t lhs_sec = lhs.tv_sec;

    while (lhs_sec-- > rhs.tv_sec) total += 1000000;
    total += lhs.tv_usec - rhs.tv_usec;

    return total;
}

/* Prints the matches to a pattern after KMP has executed */
void print_matches(char *file_name, int input_file, kmp_result matches) {
    char c;
    unsigned int line_offset, offset;
    size_t i;
    kmp_match cur_match;

    /* Go to the beginning of the file */
    if (lseek(input_file, 0, SEEK_SET) < 0) {
        perror("Error showing matches");
    }

    if (matches.num_matches == 0) {
        puts("no matches");
    } else {
        /* Iterate for every match. */
        for (i = 0; i < matches.num_matches; i++) {
            cur_match = matches.matches[i];
            printf("%s(%u,%u): ", file_name, cur_match.lineno + 1,
                cur_match.offset + 1);

            /* Seek to the line on which the match resides. */
            line_offset = matches.line_offsets[cur_match.lineno];
            if (lseek(input_file, line_offset, SEEK_SET) < 0) {
                perror("Error seeking to match");
            }

            /* Show the line up until the match. */
            for (offset = line_offset;
                offset < line_offset + cur_match.offset; offset++) {

                read(input_file, &c, 1);
                putchar(c);
            }

            /* Turn on bold. */
            printf("%c[1m", ESC);

            /* Show the matched text. */
            for (; offset < line_offset + cur_match.offset + cur_match.len;
                offset++) {

                read(input_file, &c, 1);
                putchar(c);
            }

            /* Turn off bold. */
            printf("%c[0m", ESC);

            /* Show the rest of the line. */
            while (read(input_file, &c, 1) && c != '\n') {
                putchar(c);
            }
            putchar('\n');
        }
    }
}

/* Prints the contents of an unsigned integer array */
void print_uint_array(unsigned int *a, size_t n) {
    size_t i;

    assert(a);
    for (i = 0; i < n; i++) {
        printf("%u%c", a[i], i < n - 1 ? ' ' : '\n');
    }
}

/* Returns a copy of the specified string in uppercase. */
char *strtoupper(const char *s) {
    char *out;
    size_t i, n;

    if (s) {
        n = strlen(s);
        out = (char *)xmalloc(sizeof(char) * (n + 1));
        for (i = 0; i < n; i++) {
            out[i] = toupper((unsigned char)s[i]);
        }
        out[i] = '\0';
    } else {
        out = NULL;
    }

    return out;
}

/* Converts microseconds to seconds */
float usec_to_sec(const long u) {
    return u / 1000000.0;
}

/* Safe malloc function */
void *xmalloc(size_t size) {
    void *ptr;
    ptr = malloc(size);
    if (!ptr) {
        fprintf(stderr, "Out of memory\n");
        exit(EXIT_FAILURE);
    }
    return ptr;
}

/* Safe realloc function */
void *xrealloc(void *ptr, size_t size) {
    ptr = realloc(ptr, size);
    if (!ptr) {
        fprintf(stderr, "Out of memory\n");
        exit(EXIT_FAILURE);
    }
    return ptr;
}

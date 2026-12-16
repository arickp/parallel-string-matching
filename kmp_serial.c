/***********************************************************************
 * File:        kmp_serial.c
 * Author:      Eric Popelka
 * Description: Knuth-Morris-Pratt string matching (serial version)
 * Based on:    [CLRS] Cormen et al. Introduction to Algorithms.
 *                  Cambridge, Mass.: McGraw Hill, 2007. 906-932. Print.
 ***********************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <ctype.h>
#include <fcntl.h>
#include <time.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/time.h>
#include "common.h"
#include "kmp_serial.h"

int main(int argc, char *argv[]) {
    BOOL case_sensitive, options_passed;
    char *file_path, *pattern;
    int input_file;
    long time1, time2;
    size_t pattern_len;
    unsigned int *prefix_fn;
    struct timeval start1, start2, end1, end2;
    kmp_result result;

    /* Check arguments */
    options_passed = argc > 1 && argv[1][0] == '-';
    if (argc < 3 || (options_passed && argc < 4)) {
        fprintf(stderr, "usage: %s [-i] <file> <pattern>\n", argv[0]);
        fprintf(stderr, "\t-i\t\tmatch without case sensitivity\n");
        fprintf(stderr, "\t<file>\t\tpath to input file\n");
        fprintf(stderr, "\t<pattern>\ttext to match\n");
        return EXIT_FAILURE;
    }

    /* We are case sensitive unless told otherwise */
    if (options_passed && argv[1][1] == 'i') {
        case_sensitive = FALSE;
    } else {
        case_sensitive = TRUE;
    }
#ifdef DEBUG
    printf("Comparing with%s case sensitivity\n", case_sensitive ? "" : "out");
#endif

    /* Get the pattern from the command line arguments.
     * If we're case-insensitive then make it all uppercase.
     */
    pattern_len = strlen(argv[2 + options_passed]);
    if (case_sensitive) {
        pattern = (char *)xmalloc(sizeof(char) * (pattern_len + 1));
        strncpy(pattern, argv[2 + options_passed], pattern_len + 1);
    } else {
        pattern = strtoupper(argv[2 + options_passed]);
    }

    /* Open the input file */
    file_path = argv[1 + options_passed];
    if ((input_file = open(file_path, O_RDONLY)) < 0) {
        perror("Error opening input file");
        return EXIT_FAILURE;
    }

    if (!pattern_len) {
        fputs("Pattern must not be empty\n", stderr);
        free(pattern);
        close(input_file);
        return EXIT_FAILURE;
    }

    /* Compute the prefix function */
    gettimeofday(&start1, NULL);
    prefix_fn = compute_prefix_function(pattern);
    gettimeofday(&end1, NULL);

    /* Look for matches */
    gettimeofday(&start2, NULL);
    result = kmp(input_file, pattern, prefix_fn, case_sensitive);
    gettimeofday(&end2, NULL);

    /* Show the matches */
    print_matches(file_path, input_file, result);

    /* Display performance metrics */
    time1 = get_usec_difference(end1, start1);
    time2 = get_usec_difference(end2, start2);
    printf("\ncompute prefix fn took:\t%.6fs\n", usec_to_sec(time1));
    printf("string matching took:\t%.6fs\n", usec_to_sec(time2));
    printf("total:\t\t\t%.6fs\n", usec_to_sec(time1 + time2));

    /* Clean up */
    if (close(input_file) < 0) {
        perror("Error closing input file");
    }
    free(pattern);
    free(prefix_fn);
    clear_kmp_result(&result);
    close(input_file);
    return EXIT_SUCCESS;
}

/* Function to compute the prefix function 'pi'
 * Based on CLRS (2nd ed.) p. 926
 */
unsigned int *compute_prefix_function(char *pattern) {
    unsigned int k, *prefix_fn, m, q;

    assert(pattern);
    m = strlen(pattern);
    prefix_fn = (unsigned int *)xmalloc(sizeof(unsigned int) * m);
    prefix_fn[0] = 0;
    k = 0;

    for (q = 1; q < m; q++) {
        while (k > 0 && pattern[k] != pattern[q]) {
            k = prefix_fn[k - 1];
        }
        if (pattern[k] == pattern[q]) {
            k++;
        }
        prefix_fn[q] = k;
    }

#ifdef DEBUG
    puts("Prefix function array:");
    print_uint_array(prefix_fn, m);
#endif

    return prefix_fn;
}

/* Knuth-Morris-Pratt string matcher.
 *
 * Returns: an array of the offsets (if any) in the file where the pattern
 * is matched.
 *
 * Based on CLRS (2nd ed.) p. 926
 */
kmp_result kmp(int input_file, char *pattern, unsigned int *prefix_fn,
    BOOL case_sensitive) {

    BOOL eof_hit;
    char buffer[BUFFER_SIZE], c, prev_c;
    unsigned int file_offset, line_offset, lineno, m, q, x;
    unsigned int lineno2, line_offset2;
    ssize_t read_result, i;
    struct stat file_stats;
    kmp_match match;
    kmp_result result;

    assert(pattern);
    assert(prefix_fn);

    /* result.matches will be an array to store the offsets in the
     * file in which the pattern occurs
     */
    result.matches_capacity = MATCHES_INITIAL_CAPACITY;
    result.matches = (kmp_match *)xmalloc(sizeof(kmp_match) *
        result.matches_capacity);
    result.num_matches = 0;

    /* result.line_offsets[i] will tell us the offset in the file
     * where line #i starts (first line is line #0). We'll have
     * to guess how many lines we think we have by looking at the
     * size of the input file.
     */
    if (fstat(input_file, &file_stats) < 0) {
        perror("Error getting input file statistics");
        exit(EXIT_FAILURE);
    }
    result.line_offsets_capacity = max(file_stats.st_size / AVG_CHARS_PER_LINE, 1);
    result.line_offsets = (unsigned int *)xmalloc(sizeof(unsigned int) *
        result.line_offsets_capacity);
    result.line_offsets[0] = 0;

    /* m is the length of the pattern to match */
    m = strlen(pattern);

    /* q holds the number of characters matched */
    q = 0;

    /* Start at the beginning of the input file */
    file_offset = lineno = line_offset = 0;
    if (lseek(input_file, file_offset, SEEK_SET) < 0) {
        perror("Error seeking to beginning of input file");
    }

    /* Read the file until EOF */
    eof_hit = FALSE;
    prev_c = '\0';
    while (!eof_hit) {
        read_result = read(input_file, &buffer, BUFFER_SIZE);
        if (read_result < 0) {
            /* A negative value was returned by 'read', so an error occurred. */
            perror("Error reading input file");
        }
        eof_hit = read_result < BUFFER_SIZE;

        for (i = 0; i < read_result; i++) {
            c = buffer[i];

            if (prev_c == '\n') {
                /* A new line has started - need to record the offset where it starts */
                if (lineno + 1 >= result.line_offsets_capacity) {
                    result.line_offsets = (unsigned int *)double_capacity(
                        result.line_offsets, &result.line_offsets_capacity,
                        sizeof(unsigned int));
                }
                result.line_offsets[++lineno] = file_offset;
                line_offset = 0;
            }

            if (!case_sensitive) {
                /* If we don't care about case, then we set the pattern to
                 * all uppercase at the beginning. Make the character
                 * to be matched uppercase, too.
                 */
                c = (char)toupper((unsigned char)c);
            }

            while (q > 0 && pattern[q] != c) {
                /* Character does not match. */
                q = prefix_fn[q - 1];
            }

            if (pattern[q] == c) {
                /* Character matches. */
                q++;
            }

            /* Did we match all of the pattern? */
            if (q == m) {
                /* Yes - let's write down where the pattern occurs.
                 * But make sure we have room for it first.
                 */
                if (result.num_matches + 1 >= result.matches_capacity) {
                    result.matches = (kmp_match *)double_capacity(result.matches,
                        &result.matches_capacity, sizeof(kmp_match));
                }

                #ifdef DEBUG
                printf("Pattern matched when I got to offset %u\n", file_offset);
                #endif

                /* To get the starting line #/offset, we'll have to look backwards
                 * a little.
                 */
                lineno2 = lineno;
                line_offset2 = line_offset;
                for (x = m; x > 0; x--) {
                    match.lineno = lineno2;
                    match.offset = line_offset2;

                    if (line_offset2 == 0) {
                        if (lineno2 > 0) {
                            line_offset2 = result.line_offsets[lineno2] -
                                result.line_offsets[lineno2 - 1] - 1;
                            lineno2--;
                        }
                    } else {
                        line_offset2--;
                    }
                }
                result.matches[result.num_matches].lineno = match.lineno;
                result.matches[result.num_matches].offset = match.offset;
                result.matches[result.num_matches].len = m;
                result.num_matches++;

                /* Now look for the next match. */
                q = prefix_fn[q - 1];
            }

            prev_c = c;
            file_offset++;
            line_offset++;
        }
    }

    result.num_lines = lineno + 1;

    #ifdef DEBUG
    puts("Line offsets array:");
    print_uint_array(result.line_offsets, result.num_lines);
    #endif

    return result;
}

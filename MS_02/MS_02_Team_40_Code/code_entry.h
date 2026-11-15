#ifndef CODE_ENTRY_H
#define CODE_ENTRY_H

#define CODE_LENGTH 3

typedef struct {
    char digits[CODE_LENGTH + 1];
    unsigned count;
} code_entry_t;

typedef enum {
    CODE_IGNORED,
    CODE_DIGIT_ADDED,
    CODE_COMPLETE,
    CODE_CLEARED
} code_result_t;

void code_entry_reset(code_entry_t *entry);

code_result_t code_entry_process(code_entry_t *entry,
                                 char key);

#endif
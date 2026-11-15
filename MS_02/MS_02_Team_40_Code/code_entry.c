#include "code_entry.h"

void code_entry_reset(code_entry_t *entry)
{
    entry->count = 0;

    for (unsigned i = 0; i <= CODE_LENGTH; i++) {
        entry->digits[i] = '\0';
    }
}

code_result_t code_entry_process(code_entry_t *entry,
                                 char key)
{
    /* Our test convention: '*' clears the entered code. */
    if (key == '*') {
        code_entry_reset(entry);
        return CODE_CLEARED;
    }

    /* Ignore everything except digits. */
    if (key < '0' || key > '9') {
        return CODE_IGNORED;
    }

    /* Keep a completed code unchanged until cleared. */
    if (entry->count >= CODE_LENGTH) {
        return CODE_IGNORED;
    }

    entry->digits[entry->count] = key;
    entry->count++;

    entry->digits[entry->count] = '\0';

    if (entry->count == CODE_LENGTH) {
        return CODE_COMPLETE;
    }

    return CODE_DIGIT_ADDED;
}

#ifndef SECURITY_COMMANDS_H
#define SECURITY_COMMANDS_H

typedef enum
{
    SEC_ACCESS_GRANTED,
    SEC_ACCESS_DENIED,
    SEC_PIN_CHANGED,
    SEC_LOCKED_OUT,
    SEC_STORAGE_ERROR
} SecurityCommandResult;
SecurityCommandResult Security_ExecuteLine(const char *line);

#endif

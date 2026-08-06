/*
 * Copyright (c) XMEDIA. All rights reserved.
 */
#include <stdio.h>

void dump_data(unsigned char* buf, unsigned int size, const char* file_path)
{
    FILE* fp = fopen(file_path, "a+");

    if (fp == NULL) {
        return;
    }

    fwrite(buf, 1, size, fp);

    fclose(fp);
}

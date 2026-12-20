#include "preview.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc == 1)
        return cp_settings_ui(argc, argv, NULL);
    if (argc == 3 && !strcmp(argv[1], "--render"))
        return cp_settings_ui(argc, argv, argv[2]);
    fprintf(stderr, "Usage: cute-preview [--render FILE.png]\n");
    return 2;
}

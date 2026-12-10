#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <pwd.h>
#include <grp.h>
#include <time.h>

int print_file(const char *path)
{
    struct stat sb;
    struct passwd *owner;
    struct group *group;
    struct tm *mtime;
    char rights[11];
    char date[32];
    const char *name, *end;
    int j;

    if (lstat(path, &sb) == -1)
    {
        perror(path);
        return 1;
    }

    if (S_ISDIR(sb.st_mode))
        rights[0] = 'd';
    else if (S_ISREG(sb.st_mode))
        rights[0] = '-';
    else
        rights[0] = '?';

    for (j = 0; j < 9; j++)
    {
        rights[j + 1] = (sb.st_mode & (0400 >> j))
                        ? "rwxrwxrwx"[j] : '-';
    }

    rights[10] = '\0';

    printf("%s %3lu ", rights, (unsigned long)sb.st_nlink);

    owner = getpwuid(sb.st_uid);

    if (owner != NULL)
        printf("%-12s ", owner->pw_name);
    else
        printf("%-12lu ", (unsigned long)sb.st_uid);

    group = getgrgid(sb.st_gid);

    if (group != NULL)
        printf("%-12s ", group->gr_name);
    else
        printf("%-12lu ", (unsigned long)sb.st_gid);

    if (S_ISREG(sb.st_mode))
        printf("%10lld ", (long long)sb.st_size);
    else
        printf("%10s ", "");

    mtime = localtime(&sb.st_mtime);

    if (mtime == NULL ||
        strftime(date, sizeof(date), "%Y-%m-%d %H:%M", mtime) == 0)
    {
        strcpy(date, "?");
    }

    // убираем из выводимого имени путь и завершающие '/'
    end = path + strlen(path);

    while (end > path + 1 && end[-1] == '/')
        end--;

    name = end;

    while (name > path && name[-1] != '/')
        name--;

    if (name == end)
        name = path;

    printf("%s %.*s\n", date, (int)(end - name), name);

    return 0;
}

int main(int argc, char *argv[])
{
    int i;
    int result = 0;

    if (argc == 1)
        return print_file(".");

    for (i = 1; i < argc; i++)
    {
        if (print_file(argv[i]) != 0)
            result = 1;
    }

    return result;
}
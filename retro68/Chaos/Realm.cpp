// Realm.cpp - the current realm's configuration path. Reconstructed from
// Chaos.exe; module name inferred (0x004BE300, between Grimoire.cpp and
// Intrface.cpp).

#include <string.h>

#include "Chaos.h"

RealmPath g_Realm; // 0x006BAA00

// Chaos.exe 0x004BE300 (__fastcall): the realm's name is the folder its
// cfg lies in ("realms\celtic\celtic.cfg" -> "celtic"); false when the
// path has no such folder.
bool Realm_SetNameFromPath(RealmPath *realm)
{
    char path[0x100];
    strcpy(path, realm->m_szPath);
    char *slash = strrchr(path, '\\');
    char *other = strrchr(path, '/');
    if (other <= slash)
        other = slash;
    if (other == NULL)
        return false;
    *other = 0;
    slash = strrchr(path, '\\');
    other = strrchr(path, '/');
    if (other <= slash)
        other = slash;
    if (other == NULL || other[1] == 0)
        return false;
    strcpy(realm->m_szName, other + 1);
    return true;
}

#pragma once

// Goes to the default folder when the game files are not in the current one
void GoToGameFolder(void);

// False when files the game can't start without are missing, message then lists the first of them.
// Without this check the game would wait for a missing TXD forever.
bool FindGameFiles(char *message, size_t size);

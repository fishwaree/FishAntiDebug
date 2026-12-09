// fishdebug.cpp : This file contains the 'main' function. Program execution begins and ends there.

#include <iostream>
#include "include/fish.h"

int main()
{
    bool isDebugging = fishantidebug::isDebugging(false);
    if (isDebugging)
        printf("[!] debugging detected.\n");
    else
        printf("[+] no debugging detected.\n");

    system("pause");
}
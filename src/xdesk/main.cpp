/**************************************************************\
Edition:
##  @date 06/09/2026 by @author Tsukini

File Name:
##  @file main.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#ifdef _WIN32
    #include <windows.h> // SetConsoleOutputCP (before libutils: its _unused macro clashes)
#endif
#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xdesk/Desktop.hpp"
#include <exception>
#include <iostream>

_cold int main(int argc, char* argv[])
{
    #ifdef _WIN32
        SetConsoleOutputCP(CP_UTF8); // the texts hold non-ASCII characters
    #endif

    // Init core class ...
    xdesk::Desktop core;

    try {
        // Call to the main endpoint
        core.init(argc, argv);
        core.run();
    } catch (const utils::exception::IException& e) { // Custom error
        if (e.isNone() && e.getCode() == utils::exception::InternalCode::Exit) return OK; // Exit - no error
        std::cerr << e.formated() << std::endl;
        return KO;
    } catch (const std::exception& e) { // Standard error
        std::cerr << e.what() << std::endl;
        return KO;
    }
    return core.exit();
}

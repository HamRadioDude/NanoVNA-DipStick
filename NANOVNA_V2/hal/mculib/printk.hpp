/* DipStick hal (GPL v3 or later): printk() and printk1() add a line to the message log
 * (see message_log.hpp). Define MCULIB_DISABLE_PRINTK to compile them out. */
#pragma once
#ifdef MCULIB_DISABLE_PRINTK
#define printk(...) ((void)0)
#define printk1(a) ((void)0)
#else
#include <mculib/message_log.hpp>
#define printk(...) mculib::messageLog.printf(__VA_ARGS__)
#define printk1(a) mculib::messageLog.append(a)
#endif

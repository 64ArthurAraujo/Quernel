#pragma once

#define QUER_INFORMATIONAL 1 /* Enable informational logging */
#define QUER_DEBUG         1 /* Enable debug level logging */
#define QUER_ERR           1 /* Enable error logging */
#define QUER_QTEST         0 /* Enables the quernel unit testing */ 
#define QUER_QTEST_VERBOSE 0 /* Toggles the printing of success messages within qtest */

#define QUER_ATA_TIMEOUT 1 /* Toggles the timeout for ATA instructions to resolve (If disabled the kernel may freeze waiting for an ATA status forever) */ 

#define QUERNEL_BANNER     "Quernel version 0.0.0.i686\n" /* The first message that is printed out when the kernel boots (keep the \n) */

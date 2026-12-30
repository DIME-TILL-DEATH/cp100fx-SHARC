/* FIR accelerator register storage (read-to-clear modeled by the test). */
static volatile unsigned int pmctl1, firctl1, firdmastat, cpfir;
#define pPMCTL1 (&pmctl1)
#define pFIRCTL1 (&firctl1)
#define pFIRDMASTAT (&firdmastat)
#define pCPFIR (&cpfir)

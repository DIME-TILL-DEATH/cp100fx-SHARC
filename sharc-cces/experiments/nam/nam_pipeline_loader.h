#ifndef NAM_PIPELINE_LOADER_H
#define NAM_PIPELINE_LOADER_H
/* N2P1 octets packed into little-endian 32-bit SHARC words. */
int nam_pipeline_load(const unsigned long dm *image, unsigned long words);
int nam_pipeline_check_reset(void);
#endif

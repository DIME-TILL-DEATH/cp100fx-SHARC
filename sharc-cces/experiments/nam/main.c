/*
 * Minimal entry point for the isolated A2-Full assembler/linker probe.
 * The pipeline is retained by the LDF but is not executed by this probe.
 */
int main(void)
{
    for (;;) {
        /* Wait for debugger halt; no audio or model data is touched. */
    }
}

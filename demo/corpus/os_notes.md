# Operating Systems — CPU Scheduling

When many processes compete for the processor, the kernel picks which runnable
task runs next. Round-robin gives each task a time slice. Priority queues can
starve low-priority work unless you age waiting tasks. Context switches save
registers and flush some pipeline state, so overly short quanta waste cycles.

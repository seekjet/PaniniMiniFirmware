#ifndef NRFX_GLUE_H__
#define NRFX_GLUE_H__

#include <stdint.h>
#include <stdbool.h>

#include "cmsis_compiler.h"
#include "core_cm4.h"   // NVIC_* + IRQn_Type on Cortex-M4

/* ---- Assertions ----
 * You can make this trap, blink, or just loop forever.
 */
#ifndef NRFX_ASSERT
#define NRFX_ASSERT(condition) do { if (!(condition)) { __BKPT(0); while (1) {} } } while (0)
#endif

/* ---- IRQ control (per-IRQ) ---- */
#ifndef NRFX_IRQ_ENABLE
#define NRFX_IRQ_ENABLE(irq_number)    NVIC_EnableIRQ((IRQn_Type)(irq_number))
#endif

#ifndef NRFX_IRQ_DISABLE
#define NRFX_IRQ_DISABLE(irq_number)   NVIC_DisableIRQ((IRQn_Type)(irq_number))
#endif

#ifndef NRFX_IRQ_PRIORITY_SET
#define NRFX_IRQ_PRIORITY_SET(irq_number, priority) \
    NVIC_SetPriority((IRQn_Type)(irq_number), (priority))
#endif

/* ---- Global critical sections (optional but commonly used) ---- */
#ifndef NRFX_CRITICAL_SECTION_ENTER
#define NRFX_CRITICAL_SECTION_ENTER()  \
    uint32_t primask = __get_PRIMASK(); \
    __disable_irq();
#endif

#ifndef NRFX_CRITICAL_SECTION_EXIT
#define NRFX_CRITICAL_SECTION_EXIT()   \
    if (!primask) { __enable_irq(); }
#endif

#ifndef NRFX_MEMORY_BARRIER
#define NRFX_MEMORY_BARRIER() __DMB()
#endif

#endif /* NRFX_GLUE_H__ */

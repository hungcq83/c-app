/**
 * @file compiler.h
 * @brief Compiler abstraction layer for GCC and IAR compatibility
 * 
 * This header provides macros to handle differences between
 * ARM GCC and IAR Embedded Workbench compilers.
 */

#ifndef COMPILER_H
#define COMPILER_H

/*============================================================================
 * COMPILER DETECTION
 *============================================================================*/

#if defined(__ICCARM__)
    /* IAR Embedded Workbench for ARM */
    #define COMPILER_IAR        1
    #define COMPILER_NAME       "IAR"
#elif defined(__GNUC__)
    /* GNU GCC */
    #define COMPILER_GCC        1
    #define COMPILER_NAME       "GCC"
#else
    #error "Unsupported compiler. Use IAR or GCC."
#endif

/*============================================================================
 * PACKED STRUCTURES
 *============================================================================*/

#if defined(COMPILER_IAR)
    /* IAR uses __packed before the struct keyword */
    #define PACKED_STRUCT_BEGIN     __packed
    #define PACKED_STRUCT_END
    #define PACKED_ATTR
#elif defined(COMPILER_GCC)
    /* GCC uses __attribute__((packed)) after the struct */
    #define PACKED_STRUCT_BEGIN
    #define PACKED_STRUCT_END
    #define PACKED_ATTR             __attribute__((packed))
#endif

/*============================================================================
 * ALIGNMENT
 *============================================================================*/

#if defined(COMPILER_IAR)
    #define ALIGN(n)                _Pragma(STRINGIFY(data_alignment=n))
    #define STRINGIFY(x)            #x
#elif defined(COMPILER_GCC)
    #define ALIGN(n)                __attribute__((aligned(n)))
#endif

/*============================================================================
 * WEAK FUNCTIONS
 *============================================================================*/

#if defined(COMPILER_IAR)
    #define WEAK                    __weak
#elif defined(COMPILER_GCC)
    #define WEAK                    __attribute__((weak))
#endif

/*============================================================================
 * INTERRUPT HANDLERS
 *============================================================================*/

#if defined(COMPILER_IAR)
    #define IRQ_HANDLER             
#elif defined(COMPILER_GCC)
    #define IRQ_HANDLER             __attribute__((interrupt))
#endif

/*============================================================================
 * INLINE FUNCTIONS
 *============================================================================*/

#if defined(COMPILER_IAR)
    #define INLINE                  inline
    #define ALWAYS_INLINE           _Pragma("inline=forced")
    #define NO_INLINE               _Pragma("inline=never")
#elif defined(COMPILER_GCC)
    #define INLINE                  inline
    #define ALWAYS_INLINE           __attribute__((always_inline)) inline
    #define NO_INLINE               __attribute__((noinline))
#endif

/*============================================================================
 * SECTION PLACEMENT
 *============================================================================*/

#if defined(COMPILER_IAR)
    #define SECTION(name)           @ name
    #define USED                    __root
#elif defined(COMPILER_GCC)
    #define SECTION(name)           __attribute__((section(name)))
    #define USED                    __attribute__((used))
#endif

/*============================================================================
 * STATIC ASSERT
 *============================================================================*/

#if defined(COMPILER_IAR)
    #define STATIC_ASSERT(cond, msg)    _Static_assert(cond, msg)
#elif defined(COMPILER_GCC)
    #define STATIC_ASSERT(cond, msg)    _Static_assert(cond, msg)
#endif

/*============================================================================
 * MEMORY BARRIERS
 *============================================================================*/

#if defined(COMPILER_IAR)
    #define MEMORY_BARRIER()        __DMB()
    #define DATA_SYNC_BARRIER()     __DSB()
    #define INST_SYNC_BARRIER()     __ISB()
#elif defined(COMPILER_GCC)
    #define MEMORY_BARRIER()        __asm volatile("dmb" ::: "memory")
    #define DATA_SYNC_BARRIER()     __asm volatile("dsb" ::: "memory")
    #define INST_SYNC_BARRIER()     __asm volatile("isb" ::: "memory")
#endif

/*============================================================================
 * INTERRUPT CONTROL
 *============================================================================*/

#if defined(COMPILER_IAR)
    #define DISABLE_INTERRUPTS()    __disable_irq()
    #define ENABLE_INTERRUPTS()     __enable_irq()
    #define GET_PRIMASK()           __get_PRIMASK()
    #define SET_PRIMASK(x)          __set_PRIMASK(x)
#elif defined(COMPILER_GCC)
    #define DISABLE_INTERRUPTS()    __asm volatile("cpsid i" ::: "memory")
    #define ENABLE_INTERRUPTS()     __asm volatile("cpsie i" ::: "memory")
    static inline uint32_t GET_PRIMASK(void) {
        uint32_t result;
        __asm volatile("MRS %0, primask" : "=r"(result));
        return result;
    }
    static inline void SET_PRIMASK(uint32_t value) {
        __asm volatile("MSR primask, %0" :: "r"(value) : "memory");
    }
#endif

/*============================================================================
 * CRITICAL SECTION HELPERS
 *============================================================================*/

#define ENTER_CRITICAL()    do { uint32_t __primask = GET_PRIMASK(); DISABLE_INTERRUPTS()
#define EXIT_CRITICAL()     SET_PRIMASK(__primask); } while(0)

/*============================================================================
 * NOP INSTRUCTION
 *============================================================================*/

#if defined(COMPILER_IAR)
    #define NOP()                   __no_operation()
#elif defined(COMPILER_GCC)
    #define NOP()                   __asm volatile("nop")
#endif

/*============================================================================
 * BREAKPOINT
 *============================================================================*/

#if defined(COMPILER_IAR)
    #define BREAKPOINT()            __BKPT(0)
#elif defined(COMPILER_GCC)
    #define BREAKPOINT()            __asm volatile("bkpt #0")
#endif

#endif /* COMPILER_H */

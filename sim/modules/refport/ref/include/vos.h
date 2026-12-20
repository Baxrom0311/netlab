/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\vos.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/vos.h (60697 bytes). Not our work. Used under the permission recorded
 * in sim/CONTRACT.md. The only change is this header.
 *
 * The virtual-OS layer atc.h is written against. Needs a host macro: -DHOST_PC_INTEL_LINUX
 * alone satisfies the #error at line 31.
 */
/* vos.h */
/* Contains declarations for Virtual Operating System (Vos) package procedures*/

/****************************************/
/*  	  Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.     */
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/
 
#ifndef HDR_VOS_H
#define HDR_VOS_H

/* Make sure this is invoked with the appropriate settings */
// yxiong: 9/26/2005. Build AIX capture agent.
// kj: 04/27/07: Build HP Itanium Agent. 
#if !defined (HOST_PC_INTEL_WIN32) && !defined (HOST_SUN_SPARC_SOLAR) && !defined (HOST_HP_PA_HPUX) && !defined (HOST_HP_IA64_HPUX) && !defined (HOST_PC_INTEL_LINUX) && !defined (HOST_PC_PPC_LINUX) && !defined (HOST_MAC_PPC_OSX) && !defined (HOST_IBM_RS6K_AIX)
/* No host type definition, let's try to guess */
#  if defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined (_WINDOWS)
#    define HOST_PC_INTEL_WIN32
#    if defined (_AMD64_)
#      define HOST_PC_AMD_WIN64
#    endif
#  elif (sun || __sparc__ || __sparc)
#    define HOST_SUN_SPARC_SOLAR
#  else
/* No expected host type definition found.  Typically this means someone */
/* tried to compile an OPNET source file without using op_mko/op_mkema	*/
#    error ** Missing host type definition. It probably means this code needs to be compiled with op_mko or op_mkema. **
#  endif
#endif

/***** standard OS includes *****/

#if defined (__cplusplus) 

/* For bad_alloc exception in operator new 						*/
/* Some compilers (such as g++ 2.95) will generate warnings if	*/
/* operator new returns a NULL pointer instead of throwing.		*/
/* And on top of that, g++ 3.X want std::bad_alloc, not just bad_alloc */
#  if defined (__GNUC__)
#    define VOSD_NEW_BAD_ALLOC
#    include <new>
#    if (__GNUC__ >= 3)
#      define VOSD_BAD_ALLOC	std::bad_alloc
#    else
#      define VOSD_BAD_ALLOC	bad_alloc
#    endif
#  endif 

/* The FIN/FOUT support for C++ is compiled only once for code	*/
/* compiled using the same compilers as for OPNET				*/
/* (Visual C++ 6.0 on NT, SunPro 5.0 on Solaris, aCC on HPUX	*/
/* For other files (models, EMA, etc.), we must have the		*/
/* complete definition for the FIN/FOUT classes.				*/
/* Also don't inline on linux since gcc is a native compiler there */
#  if defined (__GNUC__) && defined (HOST_SUN_SPARC_SOLAR) 
#    define VOSD_FUN_CLASS_INLINE
#  endif

#endif /* defined (__cplusplus) */

/* gcc provides additional tokens to disable some warnings */
#if defined (__GNUC__)
#  define OP_GCC_ATTRIBUTE(x)			__attribute__((x))
/* check [s[n]]printf format arguments */
#  define OP_GCC_PRINTF_FORMAT_ARG(f,a)	__attribute__ ((__format__ (__printf__, f, a)))
#  define OP_DEPRECATED_CORE(reason) __attribute__((deprecated))

#elif defined (HOST_PC_INTEL_WIN32)
#  define OP_GCC_ATTRIBUTE(X)
#  define OP_GCC_PRINTF_FORMAT_ARG(f,a)
#  define OP_DEPRECATED_CORE(reason) __declspec(deprecated)

#else
#  define OP_GCC_ATTRIBUTE(X)
#  define OP_GCC_PRINTF_FORMAT_ARG(f,a)
#  define OP_DEPRECATED_CORE(reason)
#endif


// Optional reporting of deprecated APIs & data structures
# if defined (OPD_REPORT_DEPRECATED)
#   define OP_DEPRECATED(reason)		OP_DEPRECATED_CORE(reason)
# else
#   define OP_DEPRECATED(reason)
# endif

// Optional reporting of unsafe APIs & data structures
# if defined (OPD_REPORT_UNSAFE)
#   define OP_UNSAFE(reason)			OP_DEPRECATED_CORE(reason)
# else
#   define OP_UNSAFE(reason)
# endif

#include <stdio.h>
#include <time.h>
/* rfinn: 3.1.A_rel: Include definitions of standard types like size_t */
/* and off_t, which now appear in the prototypes of Vos functions. */
#include <sys/types.h>

#if defined (HOST_PC_INTEL_WIN32) 
#  include <windef.h>   /* for DWORD and co. */
#  include <winbase.h>  /* for TlsGetValue, etc. */
#else	/* UNIX - use posix threads */
#  include <pthread.h>
#  include <strings.h>	/* for strcasecmp and co */
#  include <stdarg.h>	/* for vsnprintf and co */
#endif

#include <limits.h> /* for LLONG_MAX or  _INT64_MAX */
/* Get integer limits in C++ */
#if defined (HOST_PC_INTEL_LINUX)
#  if !defined (__STDC_LIMIT_MACROS)
#     define __STDC_LIMIT_MACROS
#  endif
#  include <stdint.h>
#endif

#include "m3_language.h"

#if defined (VOS_LIB_INTERNAL) || defined (OPD_SIM_INTERNAL)
#  if defined (VOS_BASE_DEFINE)   /* File where vars are defined */
#    include "m3_export.h"
#  else
#    include "m3_libother.h" /* Other files in library */
#  endif
#else
#  include "m3_import.h" 	 /* Files outside of library */
#endif

EXTERN_C_BEGIN

/* Define core capabilites */

/* Parallel kernel is supported on all supported platforms */
#define OP_SUPPORT_PARALLEL

/* Memory source tracking is not supported by the optimized or parallel kernels */
#if defined (OPD_PARALLEL) || defined (VOSD_NO_FIN)
# ifdef OPD_SUPPORT_MEM_SOURCE_TRACKING
#  undef OPD_SUPPORT_MEM_SOURCE_TRACKING
# endif
#else
# ifndef OPD_SUPPORT_MEM_SOURCE_TRACKING
#  define OPD_SUPPORT_MEM_SOURCE_TRACKING
# endif
#endif

/* Profiling is not supported by the parallel kernels */
#ifdef OPD_PARALLEL
# ifdef OPD_SUPPORT_PROFILING
#  undef OPD_SUPPORT_PROFILING
# endif
#else
# ifndef OPD_SUPPORT_PROFILING
#  define OPD_SUPPORT_PROFILING
# endif
#endif

/* Platform specific product features */
#if defined (HOST_SUN_SPARC_SOLAR) || defined (HOST_PC_INTEL_WIN32) || defined (HOST_PC_IA64_LINUX) || defined (HOST_PC_INTEL_LINUX)
#define OP_SUPPORT_64BIT
#endif

/***** Constants *****/

/* zcai: win32_port  path separators */
#ifdef HOST_PC_INTEL_WIN32
#define PATH_SEPARATOR_STR		"\\"
#define PATH_SEPARATOR_CHAR		'\\'
#else
#define PATH_SEPARATOR_STR		"/"
#define PATH_SEPARATOR_CHAR		'/'
#endif

/* zcai: off_t not defined in sys/types.h for Windows */
#if defined (HOST_PC_INTEL_WIN32)
#define off_t _off_t
#endif

#define VOSC_FSTACK_MAXSIZE		1024
#define FSTACK_SIZE_WRAP(size) ((size)  & 0x03FF)	

/* Vos true and false */
/* (also, a Boolean error condition) */

typedef enum VosT_Boolean
	{
	VOSC_TRUE 		= 1,
	VOSC_FALSE 		= 0,
	VOSC_BOOLERR 	= -1
	} VosT_Boolean;

#define	VOSC_BOOLDBL_DISABLED	-1.0E100
                          
/* general Vos return values */
typedef	enum VosT_Fun_Status
	{
	VOSC_SUCCESS		= 1,
	VOSC_FAILURE		= -1
	} VosT_Fun_Status;

/* Parallel kernel thread index */
typedef unsigned int	VosT_Thread_Index;

/* Take advantage of compiler support for thread-local storage */
#if defined (OPD_PARALLEL)
#  if defined (HOST_PC_INTEL_WIN32)
#    define OP_THREAD_LOCAL  __declspec(thread)
#  elif defined (HOST_PC_INTEL_LINUX)
#    define OP_THREAD_LOCAL  __thread
#  else /* SUN_SPARC_SOLAR */
#    define OP_THREAD_LOCAL  __thread
#  endif
#else /* not parallel */
#  define OP_THREAD_LOCAL
#endif

/* Obsolete entries.  APIs no longer use the thread index for memory */
/* allocation.  Remaining here for client model code that uses it.	 */

#define VOSC_THREAD_INDEX_UNKNOWN	((VosT_Thread_Index) -1)
#define VOSC_THREAD_INDEX_INVALID	((VosT_Thread_Index) -2)

/* Thread index is only useful in parallel mode.  In sequential there is	*/
/* only one thread and the memory management doesn't need the index.		*/
#if defined (OPD_PARALLEL)
#  define VOS_THREAD_INDEX_ARG				VosT_Thread_Index vos_thread_index
#  define VOS_THREAD_INDEX_ARG_COMMA		VosT_Thread_Index vos_thread_index,
#  define VOS_THREAD_INDEX					vos_thread_index
#  define VOS_THREAD_INDEX_COMMA			vos_thread_index,
#  define VOS_THREAD_INDEX_UNKNOWN			VOSC_THREAD_INDEX_UNKNOWN
#  define VOS_THREAD_INDEX_UNKNOWN_COMMA	VOSC_THREAD_INDEX_UNKNOWN,
#else
#  define VOS_THREAD_INDEX_ARG				void
#  define VOS_THREAD_INDEX_ARG_COMMA
#  define VOS_THREAD_INDEX
#  define VOS_THREAD_INDEX_COMMA
#  define VOS_THREAD_INDEX_UNKNOWN		
#  define VOS_THREAD_INDEX_UNKNOWN_COMMA	
#endif

/* Thread index is required for efficiency of some core packages */
/* Individual files can declare this to avoid inefficient APIs */
#ifndef VOSD_THREAD_EFFICIENT_API_REQUIRED
#define VOSD_THREAD_EFFICIENT_API_NOT_REQUIRED 1
#endif

/* Standard length of static strings. */
#define VOSC_STR_LEN				512

/** Vos_Na constants **/

#define VOSC_NA_INT_INFINITY		0x7FFFFFFF
#define VOSC_NA_INT_UNDEF			VOSC_NA_INT_INFINITY - 1
#define VOSC_NA_INT_INVALID			-(VOSC_NA_INT_INFINITY - 2)

#define VOSC_NA_DBL_INFINITY		1.0E100
#define VOSC_NA_DBL_NEG_INFINITY	-2.0E100
#define VOSC_NA_DBL_UNDEF			(2 * VOSC_NA_DBL_INFINITY)
#define VOSC_NA_DBL_INVALID			(3 * VOSC_NA_DBL_INFINITY)
#define VOSC_NA_DBL_VECTOR_END		(4 * VOSC_NA_DBL_INFINITY)
#define VOSC_NA_DBL_UNSPEC			(2 * VOSC_NA_DBL_NEG_INFINITY)

/* Generic symbol for code that needs to know what pointer size to expect */
#if defined (HOST_SUN_SPARC_SOLAR)
#  if defined (_LP64)
#    define VOSD_64BIT_SPACE
#  endif
#endif
#if !defined (VOSD_64BIT_SPACE) && defined (OPD_64BIT_SPACE)
#  define VOSD_64BIT_SPACE
#endif

/* Some architectures are always 64-bit */
#if !defined VOSD_64BIT_SPACE
#  if defined (HOST_PC_INTEL_WIN32) && defined (_AMD64_)
#    define VOSD_64BIT_SPACE		/* always 64-bit space */
#  endif
#  if defined (HOST_PC_IA64_LINUX)
#    define VOSD_64BIT_SPACE		/* always 64-bit space */
#  endif
#endif

/* Finally dynamically check the size of pointer (if compiler supports that) */
#if !defined (VOSD_64BIT_SPACE) && defined (__GNUC__)
#  if __WORDSIZE == 64
#    define VOSD_64BIT_SPACE
#  endif
#endif


/* lpevzner 12/18/01: SPR 19079: */
/* Vos_Na constants for 64-bit integers. */
#if defined (HOST_PC_INTEL_WIN32)
#  define VOSC_NA_INT64_INFINITY		_I64_MAX
#  define VOSC_NA_UINT64_INFINITY		_UI64_MAX
#elif defined (__GNUC__)
# if defined (LLONG_MAX)
#  define VOSC_NA_INT64_INFINITY      LLONG_MAX
# else
#  define VOSC_NA_INT64_INFINITY      LONG_LONG_MAX
# endif
# if defined (ULLONG_MAX)
#  define VOSC_NA_UINT64_INFINITY     ULLONG_MAX
# else
#  define VOSC_NA_UINT64_INFINITY     ULONG_LONG_MAX
# endif
#elif defined (HOST_SUN_SPARC_SOLAR)
#  if defined (VOSD_64BIT_SPACE)
#    define VOSC_NA_INT64_INFINITY      LONG_MAX
#    define VOSC_NA_UINT64_INFINITY     ULONG_MAX
#  else
#    define VOSC_NA_INT64_INFINITY      LLONG_MAX
#    define VOSC_NA_UINT64_INFINITY     ULLONG_MAX
#  endif
#else
#  error unsupported platform / compiler
#endif 

#define VOSC_NA_INT64_UNDEF         VOSC_NA_INT64_INFINITY - 1
#define VOSC_NA_INT64_INVALID       VOSC_NA_INT64_INFINITY - 2
#define VOSC_NA_UINT64_UNDEF        VOSC_NA_UINT64_INFINITY - 1
#define VOSC_NA_UINT64_INVALID      VOSC_NA_UINT64_INFINITY - 2

/* bwilken: 7/28/99: constants small enough for floats */
#define VOSC_NA_FL_INFINITY			((float)1.0E20)
#define VOSC_NA_FL_NEG_INFINITY		((float)-2.0E20)
#define VOSC_NA_FL_UNDEF			(2 * VOSC_NA_FL_INFINITY)

#define	VOSC_NA_PI					3.14159265358979323846
#define	VOSC_NA_2PI					(2 * VOSC_NA_PI)
#define VOSC_NA_DEG_TO_RAD			(VOSC_NA_PI / 180.0)
#define VOSC_NA_RAD_TO_DEG			(180.0 / VOSC_NA_PI)
/* Value from WGS-84, World Geodetic System 1984 */
#define VOSC_EARTH_RADIUS_METERS	6378137.0

/** old compatibility constants (slated for phase out) **/

#define VOS_TRUE 				VOSC_TRUE
#define VOS_FALSE 				VOSC_FALSE
#define	VOS_SUCCESS				VOSC_SUCCESS
#define	VOS_FAILURE				VOSC_FAILURE
#define VOS_NIL					VOSC_NIL
#define	VOS_EOL					VOSC_EOL
#define VOSC_INT_INFINITY		VOSC_NA_INT_INFINITY
#define VOS_INT_INFINITY		VOSC_NA_INT_INFINITY
#define VOSC_DBL_INFINITY		VOSC_NA_DBL_INFINITY
#define VOS_DOUBLE_INFINITY		VOSC_NA_DBL_INFINITY
#define VOSC_INT_UNDEF			VOSC_NA_INT_UNDEF
#define VOSC_NA_DOUBLE_UNDEF	VOSC_NA_DBL_UNDEF

/* NIL's */
#define	VOS_ELEM_NIL 	((VosT_Ll_Elemptr) 0)
#define	VOS_CELL_NIL 	((VosT_Ll_Cell *) 0)

/* ashakula: 8/27/04: sizeof VOSC_NIL vararg argument must match the size of pointer */
#if defined (VOSD_64BIT_SPACE)
#define VOSC_NIL		(0LL)
#else
#define VOSC_NIL		(0)
#endif

/* end-of-list flag */
/* sbensouda: 1/17/07 to avoid warnings on some compilers lets cast to int first */
#define	VOSC_EOL		((void*) VOSD_LONG_CAST(-1))
#define	VOSC_EOF		0x04

/* Constants for error types when calling Vos_Error_Print (). 			*/
/* These use to be in vos_error.h, but needed to be seen by	all files. 	*/

#define	VOSC_ERROR_FAULT		0
#define	VOSC_ERROR_ABORT		1
#define	VOSC_ERROR_RECOVER		2
#define	VOSC_ERROR_WARN			3
#define	VOSC_ERROR_DIAG			4
#define VOSC_ERROR_ABORT_RETURN	5
#define VOSC_ERROR_EXCEPTION    6

/* NOTE these are bit flags ORED into the upper bits of the error type parameter */
/* for Vos_Error_Print (). The upper 16 bits are used for these flags			 */
#define VOSC_ERROR_FLAG_USE_BITS		16
#define VOSC_ERROR_FLAG_USE_MASK		0xff0000

/* This flags indicates that the error message is non-deterministic.			*/
#define VOSC_ERROR_FLAG_NONDETERMIN		(1<<(1 + VOSC_ERROR_FLAG_USE_BITS))

/* To eliminate memory allocation in FIN statements to check	*/
/* mutexes, we need to have a constant maximum rank for all		*/
/* including the ones defined in sim2.  This value will need to	*/
/* be increased if sim2 runs out of ranks.						*/
#define M3C_MUTEX_MAX_RANK			64
	
/***** Macros *****/

/* rfinn: winnt_port: Shared libraries (DLL's) in Win32 require	*/
/* these special declarations in the source code of the library	*/
/* in order to access data symbols.  (They also help efficiency	*/
/* when used with functions, but are not strictly required.)	*/
/* The syntax given works with the Microsoft compiler; if a		*/
/* different compiler is used, define DLLEXPORT and DLLIMPORT	*/
/* to the correct values on the compiler's command line.		*/

#if defined (HOST_PC_INTEL_WIN32)
#  ifndef DLLEXPORT
#    define	DLLEXPORT	__declspec (dllexport)
#  endif
#  ifndef DLLIMPORT
#    define DLLIMPORT	__declspec (dllimport)
#  endif
#endif 

/* rfinn: winnt_port: If these symbols have not been previously	*/
/* defined (as for example on non-Windows platforms), define	*/
/* them to be empty, so they won't affect the compilation.		*/
#ifndef DLLEXPORT
#  define DLLEXPORT
#endif
#ifndef DLLIMPORT
#  define DLLIMPORT
#endif

#if defined (VOS_LIB_INTERNAL) || defined (OPD_SIM_INTERNAL)
#  define VOS_IMPORT DLLEXPORT
#else
#  define VOS_IMPORT DLLIMPORT
#endif

/* Deal with differences in function names */
#if defined (HOST_PC_INTEL_WIN32)
#  ifndef STRCASECMP
#    define	STRCASECMP	_stricmp
#  endif
#  ifndef STRNCASECMP
#    define STRNCASECMP	_strnicmp
#  endif
#  ifndef snprintf
#    define	snprintf	_snprintf
#  endif
#  ifndef vsnprintf
#    define	vsnprintf	_vsnprintf
#  endif
#else
#  ifndef STRCASECMP
#    define	STRCASECMP	strcasecmp
#  endif
#  ifndef STRNCASECMP
#    define	STRNCASECMP	strncasecmp
#  endif
#endif

/* sbensouda: 03/11/2008: SPR 111421: Check for intel compiler instead. */
// yxiong: 1/19/2008. Move here instead of defining OP_SNPRINTF everywhere. 
// But this is ONLY supported by ICL.  CL doesn't deal with ... in macros
// Sankam 7/24/2006 SPR - 86240. string overflow problems, caused by 
// non-null terminated strings from snprintf. Lets make sure we add 
// null characted at the end for the result strings from snprintf.
// define and use macro OP_SNPRINTF instead of snprintf
// We need to do this only on windows.
// From http://www.la.utexas.edu/lab/software/devtool/gnu/cpp/cpp_14.html
// The `##' token paste operator has a special meaning when placed between a comma 
// and a variable argument. If you write
// #define eprintf(format, ...) fprintf (stderr, format, ##__VA_ARGS__)
// and the variable argument is left out when the `eprintf' macro is used, 
// then the comma before the `##' will be deleted. 
// sniemczyk: 2008-6-17: Adding a do {X} while (0) around the {X}
// This forces the user of this macro to put a semicolon at the end, since
// the other platforms/definitions clearly require one.
#if defined (OPD_CORE_INTERNAL)
#  if defined (HOST_PC_INTEL_WIN32) && defined (__INTEL_COMPILER)
#    define OP_SNPRINTF(b,s,f,...) 	\
	do {							\
	snprintf(b,s,f,__VA_ARGS__); 	\
	(b)[(s)-1] = 0; 				\
   	} while (0)
#  else
#    define OP_SNPRINTF snprintf
#  endif
#else
#  define OP_SNPRINTF snprintf
#endif

/** Function stack tracking and function profiling. **/

/* jplun: 6/25/99: mt_radio: A subset of the multithreading */
/* types and macros are needed for FIN.  These have been	*/
/* moved here from vos_mt.h which contains the rest.		*/
	
#if defined (HOST_PC_INTEL_WIN32) 

#  define VosT_Thread_Id		DWORD
#  define VosT_Thread_Key 		DWORD

#else	/* UNIX - use posix threads */

#  define VosT_Thread_Id		pthread_t
#  define VosT_Thread_Key 		pthread_key_t

#endif

/* Platform specific high resolution timers for profiling */
#if defined (HOST_PC_INTEL_WIN32)
typedef LARGE_INTEGER	VosT_Precision_Timing_Value;
#elif defined (HOST_SUN_SPARC_SOLAR)
typedef hrtime_t		VosT_Precision_Timing_Value;
#elif defined (HOST_PC_INTEL_LINUX)
typedef struct timespec	VosT_Precision_Timing_Value;
#else
typedef double			VosT_Precision_Timing_Value; /* until something better */
#endif

/* Opaque types */
#if defined (OPD_PARALLEL)
typedef void * VosT_Mutex_Ptr;
typedef void * VosT_Rec_Mutex_Ptr;
typedef void * VosT_Rw_Mutex_Ptr;
typedef void * VosT_Cond_Var_Ptr;
typedef void * VosT_Semaphore_Ptr;
#endif

#if defined (OPD_CORE_INTERNAL) || defined (OPD_PARALLEL)
typedef volatile int VosT_Spinlock;

VOS_IMPORT void
Vos_Spinlock_Acquire (VosT_Spinlock * spinlock_ptr);
#endif

/* Providing a scheme so that client code can insert local variables	*/
/* and code withing FIN statements.										*/
/* Variable declarations */
#ifndef FIN_PREAMBLE_DEC
#  define FIN_PREAMBLE_DEC
#endif
/* Variable assignments and arbitrary code */
#ifndef FIN_PREAMBLE_CODE
#  define FIN_PREAMBLE_CODE
#endif
/* End of function */
#ifndef FOUT_PREAMBLE
#  define FOUT_PREAMBLE
#endif

#if defined (OPD_PARALLEL)

#if defined (HOST_PC_INTEL_WIN32) 
#  define VOS_THREAD_SPECIFIC_DATA_GET(key, data_ptr, data_type)			\
		data_ptr = (data_type)TlsGetValue (key)
#else	/* UNIX - use posix threads */
#  define VOS_THREAD_SPECIFIC_DATA_GET(key, data_ptr, data_type)			\
		data_ptr = (data_type)pthread_getspecific (key)
#endif

/* Always multiple threads, so always go straight to thread-specific data */
#define FIN_THREAD_DATA_DEC	VosT_Thread_Local_Data * _op_thread_data_ptr;
#define FIN_THREAD_DATA_PTR _op_thread_data_ptr

/* Obtaining thread-specific data for FIN/profiling work */
#  define FIN_THREAD_DATA_GET												\
	VOS_THREAD_SPECIFIC_DATA_GET(VosS_Thread_Data_Key,						\
			_op_thread_data_ptr, VosT_Thread_Local_Data *);	

/* Checking that all the mutexes locked within a function are	*/
/* also unlocked in that function (to catch missing unlocks)	*/
#  if defined (VOSD_MUTEX_CHECK)
	extern int vos_mt_fstack_lockset_get (void * * lockset_array );
	extern void vos_mt_fstack_lockset_check (void * * lockset_array );

#    define FIN_UNLOCK_MATCH_DECS											\
		int			_op_fstack_unlock_match_used = VOSC_FALSE;				\
		void * 		_op_fstack_unlock_match_array [M3C_MUTEX_MAX_RANK];
#    define FIN_UNLOCK_MATCH_GET											\
        if (VosS_Mt_Perform_Lock)											\
			_op_fstack_unlock_match_used = 									\
				vos_mt_fstack_lockset_get (_op_fstack_unlock_match_array);
#    define FIN_UNLOCK_MATCH_CHECK											\
        if (_op_fstack_unlock_match_used == VOSC_TRUE) 						\
			vos_mt_fstack_lockset_check (_op_fstack_unlock_match_array);

#  else /* NOT defined (VOSD_MUTEX_CHECK) */
#    define FIN_UNLOCK_MATCH_DECS
#    define FIN_UNLOCK_MATCH_GET
#    define FIN_UNLOCK_MATCH_CHECK
#  endif /* defined (VOSD_MUTEX_CHECK) */

#else /* !defined OPD_PARALLEL */
#  define FIN_THREAD_DATA_DEC
#  define FIN_THREAD_DATA_GET
#  define FIN_THREAD_DATA_PTR	(&VosS_Single_Thread_Local_Data)

#  define FIN_UNLOCK_MATCH_DECS
#  define FIN_UNLOCK_MATCH_GET
#  define FIN_UNLOCK_MATCH_CHECK

#endif /* !defined OPD_PARALLEL */

/* Profiling definitions that exists regardless of whether	*/
/* profiling is actually enabled.							*/
	
/* Provide a mechanism so that model functions with FIN can be traced in ODB */
/* This can also be used in internal debugging by adding || defined (VOSC_DEBUG_BUILD) */
/* but it will eliminate the use of tracing in ODB							*/ 
#if defined (VOSD_FIN_TRACING)
#  define FIN_TRACING														\
		if (VosS_Debug_Tracing)												\
				(*VosS_Debug_Tracing_Proc)(VOSC_TRUE);
#  define FOUTRET_TRACING													\
		if (VosS_Debug_Tracing)												\
				(*VosS_Debug_Tracing_Proc)(VOSC_FALSE);
#else
#  define FIN_TRACING
#  define FOUTRET_TRACING
#endif /* defined VOSD_FIN_TRACING */

/* Keep track of time spent in "opnet" (e.g., kernel) or "user"		*/
/* (e.g., model) code.												*/

#if defined (OPD_CORE_INTERNAL)
#  define PROF_TRACK_OPNET_API	1
#else
#  define PROF_TRACK_OPNET_API	0
#endif

#if defined (OPD_SUPPORT_PROFILING) && (defined (OPD_CORE_INTERNAL) || defined (VOSD_PROFILE))
#  define PROFILE_CALL_TRACK(fptr, pptr, out_time)						\
		Vos_Prof_Fun_Exit(fptr, pptr, out_time, PROF_TRACK_OPNET_API)
#else
#  define PROFILE_CALL_TRACK(fptr, pptr, out_time)
#endif

/* jplun: 5/8/98: Distinguish between C and C++ versions */

#if !defined (__cplusplus)

/* Original C version */
#if defined (OPD_SUPPORT_PROFILING)
#  define PROFILE_ENTRY_DEC_CORE											\
	static VosT_Prof_Fundesc *	_op_fundesc_ptr = VOSC_NIL;					\
	VosT_Prof_Struct			_op_profile_struct;

//* End part of the FIN, where we set things up and finish by 	*/
/* getting the time just before the actual function itself.		*/
#  define PROFILE_ENTRY_CORE(fun_name)										\
	if (VosE_Function_Profiling)											\
		{																	\
		if (!_op_fundesc_ptr)												\
			_op_fundesc_ptr = Vos_Prof_Fun_Register (fun_name, 				\
				PROF_TRACK_OPNET_API);										\
		Vos_Prof_Fun_Enter (_op_fundesc_ptr, &_op_profile_struct);			\
		_op_profile_struct.in_time = Vos_Precision_Timing_Value_Get ();		\
		}

/* Function is done with its work (apart from the optional return)	*/
/* We now get the time right after the function itself, and before	*/
/* the post-work.													*/
#  define PROFILE_EXIT_CORE											\
	if (VosE_Function_Profiling)									\
		{															\
		PROFILE_CALL_TRACK (_op_fundesc_ptr, &_op_profile_struct,	\
			Vos_Precision_Timing_Value_Get ());						\
		}	

#else 	/* !defined (OPD_SUPPORT_PROFILING) */

#define PROFILE_ENTRY_DEC_CORE
#define PROFILE_EXIT_CORE
#define PROFILE_ENTRY_CORE(fun_name)

#endif	/* defined (OPD_SUPPORT_PROFILING) */

/* Some parts of an application may not want to be exposed to the user. 	*/
/* Thus profiling capability must be built into the code by explicitly 		*/
/* turning it on with the VOSD_PROFILE compile flag.						*/
#  if defined (VOSD_PROFILE)
#    define PROFILE_ENTRY_DEC			PROFILE_ENTRY_DEC_CORE
#    define PROFILE_ENTRY(fun_name)		PROFILE_ENTRY_CORE(fun_name)
#    define PROFILE_EXIT				PROFILE_EXIT_CORE
#  else /* NOT defined (VOSD_PROFILE) */
#    define PROFILE_ENTRY_DEC			/* Do no profiling.	*/
#    define PROFILE_ENTRY(fun_name)		/* Do no profiling.	*/
#    define PROFILE_EXIT				/* Do no profiling.	*/
#  endif /* defined (VOSD_PROFILE) */

/* Handle these macros appropriately if an ANSI C compiler is used.		*/
/* Note that if FIN is defined to use STRINGIFY, it doesn't work		*/
/* as desired under ANSI C if the argument is itself a macro, as		*/
/* for KP procedures; e.g. where you want "op_dist_outcome (dist_ptr)"	*/
/* you get "prim_dist_outcome ((Distribution *) (dist_ptr))" instead.	*/
/* STRINGIFY is still useful in other cases.  -- rfinn 30-SEP-93		*/
/* Also provide the flag M3D_ANSI_STRINGIZE, which can be defined to	*/
/* indicate that the compiler is non-ANSI but uses the ANSI-style		*/
/* stringification operator; set comp_flags = "-DM3D_ANSI_STRINGIFY"	*/

#  if defined(__STDC__) || defined(M3D_ANSI_STRINGIFY)
#    define STRINGIFY(x)	#x
#  else /* NOT defined (__STDC__) && NOT defined (M3D_ANSI_STRINGIFY) */
#    define STRINGIFY(x)	"x"	
#  endif /* __STDC__ || M3D_ANSI_STRINGIFY */


/* zcai: win32_port 3/14/98: Now we use Windows structured exception handling */
/* mechanism to catch memory access violations like null pointer dereferences.*/
/* However, when an exception happens, Windows will first unwind stack (change*/
/* stack pointer ) before executing our exception handling code (printing call*/
/* stack), which also pushes some stuff to stack. This will corrupt the first */
/* several entries of our function call history if we still make them local   */
/* variables (i.e. allocated on stack). So now we preallocate an array to hold*/
/* our function call stack, not relying on system's stack for storage.  See   */
/* also VOS_FSTACK_BASE_DECS when the array is declared.                      */	

#  if defined (HOST_PC_INTEL_WIN32)
#    define FIN_LOCAL_DEC	VosT_Fstack_Local_Info * _op_fstack_local_info_ptr;
#    define FIN_LOCAL_SET(index)	\
		_op_fstack_local_info_ptr = &(FIN_THREAD_DATA_PTR->fstack_data [index]);
#    define FIN_LOCAL_PTR	_op_fstack_local_info_ptr
#    define FIN_LOCAL_FIELD(field)	_op_fstack_local_info_ptr->field
#  else /* NOT defined (HOST_PC_INTEL_WIN32) */
#    define FIN_LOCAL_DEC	VosT_Fstack_Local_Info	_op_fstack_local_info;
#    define FIN_LOCAL_SET(index)
#    define FIN_LOCAL_PTR	&_op_fstack_local_info;
#    define FIN_LOCAL_FIELD(field)	_op_fstack_local_info.field
#  endif /* defined (HOST_PC_INTEL_WIN32) */

#  define FIN_C_SET(fstack, fstack_size)									\
	_op_fstack_size_modulo =  FSTACK_SIZE_WRAP (fstack_size);				\
	FIN_LOCAL_SET(_op_fstack_size_modulo);									\
	fstack [_op_fstack_size_modulo] = FIN_LOCAL_PTR;						\
	FIN_LOCAL_FIELD(_op_current_fstack_size) = ++fstack_size;


#  define FIN_COMMON_CORE												    \
	FIN_PREAMBLE_DEC														\
	FIN_LOCAL_DEC															\
	PROFILE_ENTRY_DEC														\
 	FIN_THREAD_DATA_DEC														\
 	FIN_UNLOCK_MATCH_DECS													\
    int _op_fstack_size_modulo;												\
																			\
	FIN_THREAD_DATA_GET														\
    FIN_UNLOCK_MATCH_GET													\
	FIN_C_SET (FIN_THREAD_DATA_PTR->fstack, FIN_THREAD_DATA_PTR->fstack_size);\
	FIN_LOCAL_FIELD(_op_static_info_ptr) = &_op_fstack_static_info;			\
	FIN_LOCAL_FIELD(_op_current_call_number) = ++_op_fstack_static_info._op_num_calls;\
	FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__;						\
	PROFILE_ENTRY (_op_fstack_static_info._op_func_name)

/* ashakula: 9/21/05: bulk of code that is only executed when error is detected */
/* moved into a separate function to reduce the size code generated for each FOUT/FRET */
#  define DISCREP_CHECK(fstack, fstack_size)								\
FIN_UNLOCK_MATCH_CHECK														\
if (FIN_LOCAL_FIELD(_op_current_fstack_size) != fstack_size)				\
	{																		\
	Vos_Error_Fstack_Discrepancy_Detected (FIN_LOCAL_FIELD(_op_current_fstack_size),	\
		fstack_size, fstack);												\
	}

/* rfinn: opt_kernel: If compiling for an "optimized" kernel, */
/* turn FIN, FOUT, FRET, etc. into no-ops. */
/* Almost: we still need to leave the PREAMBLE part since this is used by	*/
/* process models to make accessing state variables easier.					*/

#  if defined (VOSD_NO_FIN)
	
#	 if defined(OPD_PARALLEL) && !defined (OPD_CORE_INTERNAL)
#	   define FIN(fname)						\
		OP_SIM_CONTEXT_DECLARE					\
		FIN_PREAMBLE_DEC						\
		OP_SIM_CONTEXT_OBTAIN					\
		FIN_PREAMBLE_CODE
#	 else	/* not client parallel code */
#      define FIN(fname)						\
		FIN_PREAMBLE_DEC						\
		FIN_PREAMBLE_CODE
#	 endif

#	 if defined (OPD_CORE_INTERNAL)
#  	   define FIN_MT(fname)
#	 else
#  	   define FIN_MT(fname)						\
		FIN_PREAMBLE_DEC						\
		FIN_PREAMBLE_CODE
#	 endif

#    if defined (OPD_CORE_INTERNAL)
#      define FIN_PROF(fname)	FIN(fname)
#    endif

#    define FOUT 			\
	{						\
	FOUT_PREAMBLE			\
	return;					\
	}
#    define FRET(rval)		\
	{						\
	FOUT_PREAMBLE			\
	return rval;			\
	}

#    define FOUT_PROF		FOUT
#    define FRET_PROF(rval)	FRET(rval)

#  else /* NOT defined (VOSD_NO_FIN) */

/* Updated model code that somehow get the simulation context itself */
#    define FIN_MT(fname)													\
		static VosT_Fstack_Static_Info _op_fstack_static_info = { 0, #fname };\
		FIN_COMMON_CORE														\
		FIN_TRACING															\
		FIN_PREAMBLE_CODE

#    if defined(OPD_PARALLEL) && !defined (OPD_CORE_INTERNAL)

/* Old model code that needs to obtain parallel simulation context to use KPs */
#	   define FIN(fname)													\
		static VosT_Fstack_Static_Info _op_fstack_static_info = { 0, #fname};\
		OP_SIM_CONTEXT_DECLARE												\
		FIN_COMMON_CORE;													\
		OP_SIM_CONTEXT_OBTAIN												\
		FIN_TRACING															\
		FIN_PREAMBLE_CODE;

#    else	/* not client parallel code */

#	   define FIN(fname)		FIN_MT(fname)

#      define FIN_PROF(fname)												\
		static VosT_Fstack_Static_Info _op_fstack_static_info = { 0, #fname };\
		FIN_PREAMBLE_DEC													\
		FIN_LOCAL_DEC														\
		PROFILE_ENTRY_DEC_CORE												\
	 	FIN_THREAD_DATA_DEC													\
	 	FIN_UNLOCK_MATCH_DECS												\
	    int _op_fstack_size_modulo;											\
																			\
		FIN_THREAD_DATA_GET													\
	    FIN_UNLOCK_MATCH_GET												\
		FIN_C_SET (FIN_THREAD_DATA_PTR->fstack, FIN_THREAD_DATA_PTR->fstack_size);\
		FIN_LOCAL_FIELD(_op_static_info_ptr) = &_op_fstack_static_info;		\
		FIN_LOCAL_FIELD(_op_current_call_number) = ++_op_fstack_static_info._op_num_calls;\
		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__;					\
		PROFILE_ENTRY_CORE (_op_fstack_static_info._op_func_name)			\
		FIN_TRACING															\
		FIN_PREAMBLE_CODE;
	
#    endif	/* parallel version */

#    define FOUTRET_C_CHECK										\
		FOUT_PREAMBLE											\
		FOUTRET_TRACING											\
		DISCREP_CHECK (FIN_THREAD_DATA_PTR->fstack,				\
			FIN_THREAD_DATA_PTR->fstack_size);					\
		FIN_THREAD_DATA_PTR->fstack_size--;

#    define FOUT												\
	{															\
	PROFILE_EXIT												\
	FOUTRET_C_CHECK												\
	return;														\
	}

#    define FRET(rval)										   	\
	{															\
	PROFILE_EXIT												\
	FOUTRET_C_CHECK												\
	return rval;												\
	}

#    define FOUT_PROF											\
	{															\
	PROFILE_EXIT_CORE											\
	FOUTRET_C_CHECK												\
	return;														\
	}

#    define FRET_PROF(rval)									   	\
	{															\
	PROFILE_EXIT_CORE											\
	FOUTRET_C_CHECK												\
	return rval;												\
	}
#  endif /* VOSD_NO_FIN */

#else /* defined (__cplusplus) */

// C++ versions to handle exiting functions with exceptions

// Terminate global 'extern C {' from beginning of file
}

// Used in FSM for process models
#  define STRINGIFY(x)	#x

#  if defined (VOSD_NO_FIN)
	
#	 if defined(OPD_PARALLEL) && !defined (OPD_CORE_INTERNAL)
#	   define FIN(fname)						\
		OP_SIM_CONTEXT_DECLARE					\
		FIN_PREAMBLE_DEC						\
		OP_SIM_CONTEXT_OBTAIN					\
		FIN_PREAMBLE_CODE
#	 else	/* not client parallel code */
#      define FIN(fname)						\
		FIN_PREAMBLE_DEC						\
		FIN_PREAMBLE_CODE
#	 endif

#	 if defined (OPD_CORE_INTERNAL)
#  	   define FIN_MT(fname)						\
		FIN_THREAD_DATA_DEC						\
		FIN_THREAD_DATA_GET
#	 else
#  	   define FIN_MT(fname)						\
		FIN_PREAMBLE_DEC						\
		FIN_PREAMBLE_CODE
#	 endif

#    if defined (OPD_CORE_INTERNAL)
#      define FIN_PROF(fname)	FIN(fname)
#    endif

#    define FOUT 			\
	{						\
	FOUT_PREAMBLE			\
	return;					\
	}
#    define FRET(rval)		\
	{						\
	FOUT_PREAMBLE			\
	return rval;			\
	}

#    define FOUT_PROF			FOUT
#    define FRET_PROF(rval)	FRET(rval)

#  else /* NOT defined (VOSD_NO_FIN) */

#    if defined (OPD_PARALLEL) && !defined (OPD_CORE_INTERNAL)
#      define FIN_SIM_CONTEXT_DECLARE	OP_SIM_CONTEXT_DECLARE
#      define FIN_SIM_CONTEXT_OBTAIN	OP_SIM_CONTEXT_OBTAIN
#    else
#      define FIN_SIM_CONTEXT_DECLARE
#      define FIN_SIM_CONTEXT_OBTAIN
#    endif

#if defined (OPD_SUPPORT_PROFILING)
#    define FIN_PROF_CORE(fname)											\
	static VosT_Fstack_Static_Info _op_fstack_static_info = { 0, #fname};	\
	FIN_PREAMBLE_DEC														\
	FIN_THREAD_DATA_DEC														\
	FIN_THREAD_DATA_GET														\
	static VosT_Prof_Fundesc *	_fundesc_ptr = VOSC_NIL;					\
	VosT_Prof_Fundesc ** _fundesc_pptr;										\
	if (VosE_Function_Profiling)											\
		{																	\
		_fundesc_pptr = &_fundesc_ptr;										\
		}																	\
	else																	\
		{																	\
		_fundesc_pptr = VOSC_NIL;											\
		}																	\
	VosT_Profile_Info _op_fstack_local_info (_op_fstack_static_info, 		\
		__LINE__, FIN_THREAD_DATA_PTR, _fundesc_pptr);
#else
#    define FIN_PROF_CORE(fname)   FIN(fname)
#endif /* defined (OPD_SUPPORT_PROFILING) */

#    if defined (VOSD_PROFILE) && defined (OPD_SUPPORT_PROFILING)
#      define FIN(fname) 													\
	FIN_SIM_CONTEXT_DECLARE													\
	FIN_PROF_CORE(fname)													\
	FIN_SIM_CONTEXT_OBTAIN													\
	FIN_TRACING																\
	FIN_PREAMBLE_CODE;

#      define FIN_MT(fname) 												\
	FIN_PROF_CORE(fname)													\
	FIN_TRACING																\
	FIN_PREAMBLE_CODE;

#    else /* NOT defined (VOSD_PROFILE) */

#      define FIN_CORE(fname)												\
	static VosT_Fstack_Static_Info _op_fstack_static_info = { 0, #fname};	\
	FIN_PREAMBLE_DEC														\
	FIN_THREAD_DATA_DEC														\
	FIN_THREAD_DATA_GET														\
	VosT_Fstack_Local_Info _op_fstack_local_info (_op_fstack_static_info,	\
		__LINE__, FIN_THREAD_DATA_PTR);	

#      define FIN(fname) 													\
	FIN_SIM_CONTEXT_DECLARE													\
	FIN_CORE(fname)															\
	FIN_SIM_CONTEXT_OBTAIN													\
	FIN_TRACING																\
	FIN_PREAMBLE_CODE;

#      define FIN_MT(fname) 												\
	FIN_CORE(fname)															\
	FIN_TRACING																\
	FIN_PREAMBLE_CODE;

#    endif /* defined (VOSD_PROFILE */

#    define FIN_PROF(fname)	FIN_PROF_CORE(fname)
#    define FIN_LOCAL_FIELD(field)	_op_fstack_local_info.field

#    define FOUT 			\
	{						\
	FOUT_PREAMBLE			\
	FOUTRET_TRACING			\
	return;					\
	}
#    define FRET(rval)		\
	{						\
	FOUT_PREAMBLE			\
	FOUTRET_TRACING			\
	return rval;			\
	}

#    define FOUT_PROF			FOUT
#    define FRET_PROF(rval)	FRET(rval)

#  endif /* defined (VOSD_NO_FIN) */

// Restart C linkage for rest of definitions
extern "C" {

#endif /* !defined (__cplusplus) */

/* Common definitions for C and C++ */

/* acohen: 08/16/98. 													*/
/* Section profiling: the PROFILE_SECTION_BEGIN and ..._END macros		*/
/* must be present within the same nesting level of a function, since	*/
/* BEGIN defined the start of a block with private variables and END	*/
/* closes the same block. There can be only one END macro for each 		*/
/* BEGIN macro use. 													*/
/* sbradley: 07/24/02: Section profiling updated for extra timing calls */
/* to remove overhead of profiling block                                */
/* ashakula: 01/08/03: spr 30369: now takes two arguments so it can be	*/
/* used for FSM section profiling (proc_name + section) 				*/
#if defined (OPD_SUPPORT_PROFILING)
#  define PROFILE_SECTION_BEGIN_CORE(sn, sl)								\
	{																		\
	static VosT_Prof_Fundesc *	secdesc_ptr_## sl = VOSC_NIL;				\
	VosT_Prof_Struct 			prof_struct_## sl;							\
	if (VosE_Function_Profiling)											\
		{																	\
		if (!secdesc_ptr_ ## sl)											\
			secdesc_ptr_ ## sl = Vos_Prof_Fun_Register (sn, 				\
				PROF_TRACK_OPNET_API);										\
		Vos_Prof_Fun_Enter (secdesc_ptr_## sl, &prof_struct_## sl);			\
		prof_struct_## sl.in_time = Vos_Precision_Timing_Value_Get ();		\
		}

#  define PROFILE_SECTION_END_CORE(sl)								\
	if (VosE_Function_Profiling)									\
		{															\
		PROFILE_CALL_TRACK (secdesc_ptr_## sl, &prof_struct_## sl,	\
			Vos_Precision_Timing_Value_Get ());						\
		}															\
	}
#endif

/* PROFILE_SECTION_ALWAYS is defined regardless VOSD_PROFILE_SECTION */
/* But still need profiling to be enabled.							 */
/* PROFILE_SECTION is only defined with profiling and VOSD_PROFILE_SECTION */
#if !defined (VOSD_NO_FIN) && defined (VOSD_PROFILE) && defined (OPD_SUPPORT_PROFILING)
#  define PROFILE_SECTION_ALWAYS_BEGIN(sec_name)	PROFILE_SECTION_BEGIN_CORE(#sec_name, sec_name)
#  define PROFILE_SECTION_ALWAYS_END(sec_name)		PROFILE_SECTION_END_CORE(sec_name)
#  if defined (VOSD_PROFILE_SECTION)
#    define PROFILE_SECTION_BEGIN(sec_name)	PROFILE_SECTION_BEGIN_CORE(#sec_name, sec_name)
#    define PROFILE_SECTION_END(sec_name)	PROFILE_SECTION_END_CORE(sec_name)
#  else
#    define PROFILE_SECTION_BEGIN(sec_name)	
#    define PROFILE_SECTION_END(sec_name)
#  endif
#else /* defined (VOSD_NO_FIN) || !defined (VOSD_PROFILE) */
#  define PROFILE_SECTION_ALWAYS_BEGIN(sec_name)
#  define PROFILE_SECTION_ALWAYS_END(sec_name)
#  define PROFILE_SECTION_BEGIN(sec_name)
#  define PROFILE_SECTION_END(sec_name)
#endif

#define	FPROP(rexp) \
	if ((rexp) == VOSC_FAILURE) FRFAIL

#define	FROK	FRET (VOSC_SUCCESS)
#define	FRFAIL	FRET (VOSC_FAILURE)

#if defined (VOSD_NO_FIN)
#  define BIN
#  define BOUT
#else
#  define BIN		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__;
#  define BOUT	BIN
#endif /* VOSD_NO_FIN */

/* Used to 1) clearly mark an argument as unused (for callback functions) */
/* 2) prevent any unwanted use of the argument, and 3) eliminate warnings */ 
#if defined(__cplusplus)
/* Simply eliminate the name */
#  define VOS_ARG_UNUSED(arg_name)
#else
/* Rename to something unlikely to be used */
#  define VOS_ARG_UNUSED(arg_name)	unused_arg_ ## arg_name
#endif

/***** typedefs *****/
/* adunn: 10/5/2001: Creating platform-independent constant for maximum 	*/
/* path length.																*/
/* syaramakala: 11/18/05: Moved definition here from vos_file.h since 		*/
/* VOSC_PATH_LEN is defined here. 											*/
#if defined(PATH_MAX)
#define VOSC_FILE_PATH_MAX_LEN PATH_MAX
#elif defined(MAX_PATH)
#define VOSC_FILE_PATH_MAX_LEN MAX_PATH
#elif defined(MAXPATHLEN)
#define VOSC_FILE_PATH_MAX_LEN MAXPATHLEN
#else
#define VOSC_FILE_PATH_MAX_LEN 1024
#endif

/* ypan: 12/21/07: SPR-108357 */
#if VOSC_FILE_PATH_MAX_LEN >= 1024
#define VOSC_PATH_LEN		VOSC_FILE_PATH_MAX_LEN
#else
#define VOSC_PATH_LEN		1024
#endif

typedef	char 				VosT_Path [VOSC_PATH_LEN];

/* syaramakala: 10.24.05: Maximum filename length. Solaris 7+, 	*/
/* Win95/2k+, Linux support 255 character filenames. 			*/
#define VOSC_FILENAME_LEN	255

typedef void *	VosT_Address;

/* byte-specific numeric types */
#if defined (HOST_SUN_SPARC_SOLAR)
#  include <sys/int_types.h>
// yxiong: 9/26/2005. Build AIX capture agent.
// kj: 04/27/07: PRJ 6898. 
#elif defined (HOST_HP_PA_HPUX) || defined (HOST_HP_IA64_HPUX) || defined (HOST_IBM_RS6K_AIX) 
#  include <sys/types.h>
#endif

// yxiong: 9/26/2005. Build AIX capture agent.
#if defined (HOST_SUN_SPARC_SOLAR) || defined (HOST_HP_PA_HPUX) || defined (HOST_HP_IA64_HPUX) || defined (HOST_IBM_RS6K_AIX)
typedef	int8_t		VosT_Int8;
typedef int16_t		VosT_Int16;
typedef int32_t		VosT_Int32;
typedef int64_t		VosT_Int64;

typedef uint8_t		VosT_uInt8;
typedef uint16_t	VosT_uInt16;
typedef uint32_t	VosT_uInt32;
typedef	uint64_t	VosT_uInt64;

typedef double		VosT_Double;
typedef float		VosT_Float;

typedef long		VosT_Ptr_Int;	// int wide enough to hold a pointer
typedef unsigned long		VosT_Ptr_uInt;	//yxiong: 1/19/2008. int wide enough to hold a pointer

#  define VOSC_INT32_MIN	INT32_MIN
#  define VOSC_INT32_MAX	INT32_MAX
#  define VOSC_UINT32_MAX	UINT32_MAX

#  if defined (VOSD_64BIT_SPACE)
#    define VOSC_INT64_MAX		LONG_MAX
#    define VOSC_INT64_MIN		LONG_MIN
#    define VOSC_UINT64_MAX		ULONG_MAX
#    define VOSC_INT64_ZERO		0L
#    define VOSC_UINT64_ZERO	0UL
#    define VOSC_INT64_PREFIX	"l"
#    define VOSC_INT64_FMT		"%ld"
#    define VOSC_UINT64_FMT		"%lu"
#    define VOSC_SIZE_T_FMT		"%lu"
#  else
#    define VOSC_INT64_MAX		LLONG_MAX
#    define VOSC_INT64_MIN		LLONG_MIN
#    define VOSC_UINT64_MAX		ULLONG_MAX
#    define VOSC_INT64_ZERO		0LL
#    define VOSC_UINT64_ZERO	0ULL
#    define VOSC_INT64_PREFIX	"ll"
#    define VOSC_INT64_FMT		"%lld"
#    define VOSC_UINT64_FMT		"%llu"
#    define VOSC_SIZE_T_FMT		"%u"
#  endif

#elif defined (HOST_PC_INTEL_LINUX) || defined (HOST_PC_PPC_LINUX) || defined (HOST_MAC_PPC_OSX)
#  include <sys/types.h>
typedef	int8_t		VosT_Int8;
typedef int16_t		VosT_Int16;
typedef int32_t		VosT_Int32;
typedef int64_t		VosT_Int64;

typedef u_int8_t	VosT_uInt8;
typedef u_int16_t	VosT_uInt16;
typedef u_int32_t	VosT_uInt32;
typedef	u_int64_t	VosT_uInt64;

typedef double		VosT_Double;
typedef float		VosT_Float;

typedef long		VosT_Ptr_Int;	// int wide enough to hold a pointer
typedef unsigned long		VosT_Ptr_uInt;	//yxiong: 1/19/2008. int wide enough to hold a pointer

#  define VOSC_INT32_MIN	INT32_MIN
#  define VOSC_INT32_MAX	INT32_MAX
#  define VOSC_UINT32_MAX	UINT32_MAX

#  if defined (VOSD_64BIT_SPACE)
#    define VOSC_INT64_MAX		LONG_MAX
#    define VOSC_INT64_MIN		LONG_MIN
#    define VOSC_UINT64_MAX	    ULONG_MAX
#    define VOSC_INT64_ZERO		0L
#    define VOSC_UINT64_ZERO	0UL
#    define VOSC_INT64_PREFIX	"l"
#    define VOSC_INT64_FMT		"%ld"
#    define VOSC_UINT64_FMT		"%lu"
#    define VOSC_SIZE_T_FMT		"%lu"
#  else
#    define VOSC_INT64_MAX		LLONG_MAX
#    define VOSC_INT64_MIN		LLONG_MIN
#    if defined (ULLONG_MAX)
#      define VOSC_UINT64_MAX	ULLONG_MAX
#    else
#      define VOSC_UINT64_MAX	ULONG_LONG_MAX
#    endif
#    define VOSC_INT64_ZERO		0LL
#    define VOSC_UINT64_ZERO	0ULL
#    define VOSC_INT64_PREFIX	"ll"
#    define VOSC_INT64_FMT		"%lld"
#    define VOSC_UINT64_FMT		"%llu"
#    define VOSC_SIZE_T_FMT		"%u"

#  endif

#elif defined (HOST_PC_INTEL_WIN32)
typedef __int8				VosT_Int8;
typedef __int16				VosT_Int16;
typedef __int32				VosT_Int32;
typedef __int64				VosT_Int64;

typedef unsigned __int8		VosT_uInt8;
typedef unsigned __int16	VosT_uInt16;
typedef unsigned __int32	VosT_uInt32;
typedef unsigned __int64	VosT_uInt64;

typedef	double				VosT_Double;
typedef	float				VosT_Float;

#if defined (VOSD_64BIT_SPACE)
typedef long long	VosT_Ptr_Int;	// int wide enough to hold a pointer
typedef unsigned long long	VosT_Ptr_uInt;	//yxiong: 1/19/2008.
#else
typedef long		VosT_Ptr_Int;	// int wide enough to hold a pointer
typedef unsigned long		VosT_Ptr_uInt;	//yxiong: 1/19/2008
#endif

#  define VOSC_INT64_PREFIX	"I64"

#  define VOSC_INT32_MIN	_I32_MIN
#  define VOSC_INT32_MAX	_I32_MAX
#  define VOSC_UINT32_MAX	_UI32_MAX

#  define VOSC_INT64_MAX	_I64_MAX
#  define VOSC_INT64_MIN	_I64_MIN
#  define VOSC_UINT64_MAX	_UI64_MAX

#  define VOSC_INT64_ZERO	0
#  define VOSC_UINT64_ZERO	0

/* To deal with 32/64 length of size_t in printf statements */
#if defined (VOSD_64BIT_SPACE)
#  define VOSC_SIZE_T_FMT	"%"VOSC_INT64_PREFIX"u"
#else
#  define VOSC_SIZE_T_FMT	"%u"
#endif

#define VOSC_INT64_FMT	"%"VOSC_INT64_PREFIX"d"
#define VOSC_UINT64_FMT	"%"VOSC_INT64_PREFIX"u"

#endif

/* On Solaris and Windows, %p is equivalent to %x */
/* On Linux, %p is equivalent to %#x which automatically puts a 0x in front */
#if defined (HOST_PC_INTEL_WIN32) || defined (HOST_SUN_SPARC_SOLAR)
#  define VOSC_PTR_FMT	"0x%p"
#else /* linux */
#  define VOSC_PTR_FMT	"%p"
#endif

/* sbensouda: 12/19/06: set macro to handle casting */
#if defined (VOSD_64BIT_SPACE)
#  define VOSD_LONG_CAST(x)    (VosT_uInt64)(x)
#else
#  define VOSD_LONG_CAST(x)    (VosT_uInt32)(x)
#endif

/* Procedure: the type used for procedure pointers */
typedef	void	(*VosT_V_Proc)(void);

/* NOTE: test_proc(A,B) should return 0 if A==B, +1 if A<B, -1 if A>B */
typedef int		(*VosT_Ll_Test_Proc) (const void *elem, const void *elem2);
/* NOTE: equal_proc(A,B) should return 0 if A!=B, +1 if A==B */
typedef int		(*VosT_Ll_Equal_Proc) (const void *elem, const void *elem2);

typedef void	(*VosT_Debug_Tracing_Proc)(int entering);

/***** Linked List (Ll) Subpackage *****/

typedef void * 	VosT_Ll_Elemptr;

#if defined (OPD_CORE_INTERNAL)
/* VosT_Ll_Cell: linked-list cell */
typedef struct VosT_Ll_Cell
    {                  
    struct VosT_Ll_Cell *	next;
    struct VosT_Ll_Cell *	prev;
	VosT_Ll_Elemptr			elem_ptr;
    } VosT_Ll_Cell;

/* VosT_Ll_Desc: linked-list descriptor */
typedef struct VosT_Ll_Desc
	{ 
    int				size;
    VosT_Ll_Cell *	head_ptr;
    VosT_Ll_Cell *	tail_ptr;
    VosT_Ll_Cell *	current_ptr;
    int       		current_pos;
	int				status;		/* this field is used to differentiate */
								/* short, long and other terms lists */
	} VosT_Ll_Desc;
#else
// Client space declarations with mangled field names to avoid potential conflicts
// with macroed process model state variable names
typedef struct VosT_Ll_Cell
    {                  
    struct VosT_Ll_Cell *	_op_next;
    struct VosT_Ll_Cell *	_op_prev;
	VosT_Ll_Elemptr			_op_elem_ptr;
    } VosT_Ll_Cell;

typedef struct VosT_Ll_Desc
	{ 
    int				_op_size;
    VosT_Ll_Cell *	_op_head_ptr;
    VosT_Ll_Cell *	_op_tail_ptr;
    VosT_Ll_Cell *	_op_current_ptr;
    int       		_op_current_pos;
	int				_op_status;
	} VosT_Ll_Desc;
#endif

/* Iterator to allow concurrent traversal of a VosT_Ll_Desc  	*/
/* without affecting the list's internal state.					*/
/* This structure becomes invalid as soon as an insertion or	*/
/* a deletion is performed on the associated list.				*/
typedef struct VosT_Ll_Iterator
    {
    VosT_Ll_Desc *	lldptr;
    VosT_Ll_Cell *	head_ptr;
    VosT_Ll_Cell *	tail_ptr;
    VosT_Ll_Cell *	current_ptr;
    int				current_pos;
    } VosT_Ll_Iterator;

typedef	VosT_Ll_Desc VosT_Textlist;
 
/*** Event subpackage typedefs ***/

/*** Other typedefs ***/

/* Vos Diag macros */

#if defined (OPD_SUPPORT_PROFILING)

typedef struct vost_prof_fundesc
	{
	struct vost_prof_fundesc *	next;
	const char *				name;
	int							user_code;
	/* Overall profiling, independent of a tracked function */
	int							recurse_level;
	VosT_uInt64					num_calls;
	double						total_time;
	double						accum_child_overhead_time;
	double						child_user_time;
	double						child_opnet_time;
	/* With respect to the optional tracked function */
	VosT_uInt64					total_child_calls;
	VosT_uInt64					immed_child_calls;
	double						total_child_utime;
	double						total_child_otime;
	double						immed_child_utime;
	double 						immed_child_otime;
	VosT_Ll_Desc* 				call_srclist;
	} VosT_Prof_Fundesc;

typedef struct 
	{
	double						in_child_opnet_time;
	double						in_child_user_time;
	double						saved_caller_child_overhead_time;
	VosT_Prof_Fundesc * 		caller_ptr;
	VosT_Precision_Timing_Value	in_time;
	} VosT_Prof_Struct;

#endif

/* These datatypes are used by the new enhanced FIN/FOUT macros (see above). */
typedef struct 
	{
	VosT_uInt64		_op_num_calls;
	const char *	_op_func_name;
	} VosT_Fstack_Static_Info;

/* ygurevich: this is needed so that C++ functions have a visible	*/
/* structure definition of a VosT_Fstack_Local_Info struct because	*/
/* it's referenced in VosT_Thread_Local_Data.						*/
/**** THE FOLLOWING FIELDS MUST HAVE THE SAME ORDERING AS THE	***/
/**** C++ class VosT_Fstack_Local_Info							***/
typedef struct 
   {
   VosT_uInt64					_op_current_call_number;
   VosT_Fstack_Static_Info *	_op_static_info_ptr;
   unsigned int					_op_last_line_passed;
   int							_op_current_fstack_size;
   } VosT_Fstack_Local_Info_Base;

/* jplun: 5/8/98: but only for the C version */
#if !defined (__cplusplus)
typedef VosT_Fstack_Local_Info_Base VosT_Fstack_Local_Info;
#else /* defined (__cplusplus) */
/* pre-declare class type to use in VosT_Thread_Local_Data 	*/
/* which in turn needs VosT_Fstack_Local_Info				*/ 
class VOS_IMPORT VosT_Fstack_Local_Info;
#endif /* !defined (__cplusplus) */

/* To speed things up, all the thread-local data is stored in	*/
/* a common structure.  Anything with a FIN will access it 		*/
/* anyway, so this will eliminate redundant access for other	*/
/* data elements.												*/
/* See comments near definition of FIN_COMMON_CORE 	*/
/* for details on the need for 'fstack_data'		*/
typedef struct VosT_Thread_Local_Data
	{
	/* Information for function call stack */
	VosT_Fstack_Local_Info *	fstack [VOSC_FSTACK_MAXSIZE];
#  if defined (HOST_PC_INTEL_WIN32)
	VosT_Fstack_Local_Info_Base	fstack_data [VOSC_FSTACK_MAXSIZE];
#  endif
	int							fstack_size;
	
	/* Thread index, starting at 0 (different from thread id) 	*/
	/* to be used when accessing arrays of thread data.			*/
	VosT_Thread_Index			thread_index;

	/* Thread id, if we are traversing this list */
	VosT_Thread_Id				thread_id;

	/* To chain the threads' info */
	struct VosT_Thread_Local_Data *	next;
	} VosT_Thread_Local_Data;


/***** Pooled Memory Objects *****/

/* VosT_Obtype: Handle for a class of objects whose memory management		*/
/* is performed by Vos' POOLMEM (or pooled memory) package. The handle 		*/
/* provides	access to a descriptor that is unique for the class of objects. */
/* Each client can obtain a handle from Vos_Poolmem by "defining" the 		*/
/* object class. Thus, there can be multiple handles for each descriptor.	*/
/* 																			*/
/* The descriptor is a Vos_Poolmem internal DS and is thus opaque.			*/

typedef struct VosT_Poolmem_Class_Desc		VosT_Poolmem_Class_Desc;
typedef	VosT_Poolmem_Class_Desc *			VosT_Obtype;

/***** Internal and External global declarations for client communication *****/

M3_GLOBAL_VAR (const char * 				VosI_Package_String)
M3_GLOBAL_VAR (const char * 				VosS_Fstack_Operator_New_Err_String)


// Packed struture for frequently used globals	
typedef struct VosT_Public_Globals
	{
	// Thread local data & sim context holder are quite big & should go first
#if !defined (OPD_PARALLEL)
	char					simi_seq_context_placeholder [500];
#endif
	VosT_Thread_Local_Data	voss_single_thread_local_data;
	
	int 					vosi_fstack_check_enabled;
#if defined (OPD_PARALLEL)
	int						voss_mt_perform_lock;
	VosT_Thread_Key 		voss_thread_data_key;
#endif
#if defined (OPD_SUPPORT_PROFILING)
	int 					vose_function_profiling;
	int						vose_prof_track_recurse;
	int						vosi_prof_track_func_name_set;
#endif
	int						voss_debug_tracing;
	VosT_Debug_Tracing_Proc	voss_debug_tracing_proc;

	// Simulation related
	int						sims_anim_active;
	
#if defined (OPD_PARALLEL)
	struct SimT_Context		* simi_sequential_context_ptr;
	VosT_Thread_Key			simi_mt_context_data_key;
#endif

	} VosT_Public_Globals;

/* sbensouda: 04/01/2008: SPR 112238: timeval has variable size depending */
/* on which platform you are using. This causes certion operations to fail */
/* op_timval should be used where consistency is needed */
#if defined (VOSD_64BIT_SPACE) && defined (HOST_PC_INTEL_LINUX)
    typedef struct op_timeval 
		{
		VosT_Int32 tv_sec;
		VosT_Int32 tv_usec;
		} op_timeval;
#else
    typedef struct timeval op_timeval;
#endif



#if defined (OPD_CORE_INTERNAL)

#include "vos_globals_int.h"

#else	

typedef struct VosT_Globals
	{
	VosT_Public_Globals	_public;
	
	} VosT_Globals;
	
#endif
	
M3_GLOBAL_VAR (VosT_Globals	VosI_Globals)

#define VosE_Function_Profiling			(VosI_Globals._public.vose_function_profiling)
#define VosE_Prof_Track_Recurse			(VosI_Globals._public.vose_prof_track_recurse)
#define VosI_Prof_Track_Func_Name_Set	(VosI_Globals._public.vosi_prof_track_func_name_set)
#define VosI_Fstack_Check_Enabled		(VosI_Globals._public.vosi_fstack_check_enabled)
#define VosS_Thread_Data_Key			(VosI_Globals._public.voss_thread_data_key)
#define VosS_Mt_Perform_Lock			(VosI_Globals._public.voss_mt_perform_lock)
#define VosS_Single_Thread_Local_Data	(VosI_Globals._public.voss_single_thread_local_data)
#define VosS_Debug_Tracing				(VosI_Globals._public.voss_debug_tracing)
#define VosS_Debug_Tracing_Proc			(VosI_Globals._public.voss_debug_tracing_proc)

#if defined (OPD_SUPPORT_ANIMATION)
#define SimS_Anim_Active				(VosI_Globals._public.sims_anim_active)
#endif	
		
/* For backward compatibility */
#define VOS_INT_DECS
#define VOS_EXT_DECS
	
/*** Procedure declarations	***/

/* Used in model code */
	
/* Protos are needed for inclusion in user code (FIN/FOUT	*/
/* macros, for instance) and are therefore explicitly		*/
/* required here.											*/
VOS_IMPORT void
Vos_Current_Time (double* time_ptr);

VOS_IMPORT VosT_Precision_Timing_Value
Vos_Precision_Timing_Value_Get (void);

VOS_IMPORT double
Vos_Precision_Timing_Seconds_Get (VosT_Precision_Timing_Value start,
	VosT_Precision_Timing_Value end);

#if defined (OPD_SUPPORT_PROFILING)
VOS_IMPORT VosT_Prof_Fundesc*
Vos_Prof_Fun_Register (const char * fname, int opnet_api);

VOS_IMPORT void
Vos_Prof_Fun_Enter (VosT_Prof_Fundesc * fun_desc_ptr, VosT_Prof_Struct * prof_ptr);

VOS_IMPORT void
Vos_Prof_Fun_Exit (VosT_Prof_Fundesc * fun_desc_ptr, VosT_Prof_Struct * prof_ptr,
	VosT_Precision_Timing_Value out_time, int opnet_api);
#endif

VOS_IMPORT void
Vos_Error_Print (int level, const char* package,
	const char* error0, const char* error1, const char * error2);

VOS_IMPORT void
Vos_Error_Fstack_Discrepancy_Detected (int current_fstack_size, 
	int expected_fstack_size, VosT_Fstack_Local_Info ** fstack);

VOS_IMPORT void
Vos_End_Program (void);

VOS_IMPORT VosT_Fun_Status	
Vos_Textlist_Append	(VosT_Textlist* tlptr, ...);
VOS_IMPORT VosT_Textlist*	
Vos_Textlist_Copy (const VosT_Textlist* old_tlptr);
VOS_IMPORT VosT_Textlist*	
Vos_Textlist_Create	(void);
VOS_IMPORT void			
Vos_Textlist_Destroy (VosT_Textlist* tlptr);
VOS_IMPORT int				
Vos_Textlist_Line_Count	(const VosT_Textlist* tlptr);
VOS_IMPORT void			
Vos_Textlist_Line_Get (VosT_Textlist* tlptr, int line_index, char* string);
VOS_IMPORT void			
Vos_Textlist_Line_Set (VosT_Textlist* tlptr, int line_index, const char* string);
VOS_IMPORT VosT_Fun_Status 
Vos_Textlist_Line_Delete (VosT_Textlist *tlptr, int line_index);
VOS_IMPORT VosT_Fun_Status 
Vos_Textlist_Line_Find (VosT_Textlist * tlptr, const char * string, int * line_num_ptr);
VOS_IMPORT void			
Vos_Textlist_Print (VosT_Textlist* tlptr);

#if defined (VOSD_DEBUG_BUILD)
VOS_IMPORT void 
Vos_Tracing_Set (VosT_Boolean enabled);
#else
#define Vos_Tracing_Set(e)
#endif

/* Indicates if the running executable is 32 or 64 bit */
VOS_IMPORT VosT_Boolean 
Vos_Is_64bit_App (void);

#if defined (__cplusplus)
/* end extern C-ness */
}

/* jplun: HP's aCC *must* have a body for operator new if it is declared  */
/* so if it is actually used, abort the program with some error message   */

/* jplun: 3/3/99: When using longjump, we can't check for stack validity	*/
/* during destruction of the VosT_Fstack_Local_Info.  A flag is used to		*/
/* prevent checks during weird jumps.										*/

/* The actual definitions are in the Vos library for the compilers used	*/
/* for building OPNET (Visual C++ on NT, SunPro's CC 5.0 on Solaris,	*/
/* and HP's aCC on HPUX.												*/
/* If another C++ compiler is used to build models or EMA program, then	*/
/* we need to have the compile definition here (at the expanse of 		*/
/* a compilation for each object file.									*/

#define VOST_FSTACK_LOCAL_INFO_CONSTRUCTOR_CORE 							\
	: _op_current_call_number (++_op_fstack_static_info._op_num_calls),		\
	  _op_static_info_ref (_op_fstack_static_info),							\
	  _op_last_line_passed (line_number),									\
	  thread_data_ptr (_op_thread_data_ptr)									\
	{																		\
	thread_data_ptr->fstack [FSTACK_SIZE_WRAP(thread_data_ptr->fstack_size++)] = this;	\
	_op_current_fstack_size = thread_data_ptr->fstack_size;					\
	}
	
#define VOST_FSTACK_LOCAL_INFO_DESTRUCTOR_CORE								\
	{																		\
	if (VosI_Fstack_Check_Enabled)											\
		{																	\
		if (_op_current_fstack_size != thread_data_ptr->fstack_size)		\
			{																\
			Vos_Error_Fstack_Discrepancy_Detected (_op_current_fstack_size,	\
				thread_data_ptr->fstack_size, thread_data_ptr->fstack);		\
			}																\
		thread_data_ptr->fstack_size--;										\
		}																	\
	}

#define VOST_FSTACK_LOCAL_INFO_NEW_BAD_ALLOC_CORE							\
	{																		\
	Vos_Error_Print (VOSC_ERROR_ABORT, VosI_Package_String,					\
		VosS_Fstack_Operator_New_Err_String,								\
		(const char *)VOSC_NIL, (const char *)VOSC_NIL);					\
	throw VOSD_BAD_ALLOC ();												\
	}
	
#define VOST_FSTACK_LOCAL_INFO_NEW_CORE										\
	{																		\
	Vos_Error_Print (VOSC_ERROR_ABORT, VosI_Package_String,					\
		VosS_Fstack_Operator_New_Err_String,								\
		(const char *)VOSC_NIL, (const char *)VOSC_NIL);					\
	return VOSC_NIL;														\
	}
	
#define VOST_PROFILE_INFO_CONSTRUCTOR_CORE									\
	: VosT_Fstack_Local_Info (_op_fstack_static_info, line_number,			\
			_op_thread_data_ptr)											\
	{																		\
	if (VosE_Function_Profiling)											\
		{																	\
		if (*fundesc_pptr == VOSC_NIL)										\
			*fundesc_pptr = Vos_Prof_Fun_Register (							\
				_op_static_info_ref._op_func_name, PROF_TRACK_OPNET_API);	\
		m_local_fundesc_ptr = *fundesc_pptr;								\
		Vos_Prof_Fun_Enter (m_local_fundesc_ptr, &m_local_profile_struct);	\
		m_local_profile_struct.in_time = Vos_Precision_Timing_Value_Get ();	\
		}																	\
	}
	
#define VOST_PROFILE_INFO_DESTRUCTOR_CORE									\
	{																		\
	if (VosE_Function_Profiling)											\
		{																	\
		PROFILE_CALL_TRACK (m_local_fundesc_ptr, &m_local_profile_struct,	\
			Vos_Precision_Timing_Value_Get ());								\
		}																	\
	}

#if defined (VOSD_FUN_CLASS_INLINE)
#  define VOST_FSTACK_LOCAL_INFO_CONSTRUCTOR 	VOST_FSTACK_LOCAL_INFO_CONSTRUCTOR_CORE
#  define VOST_FSTACK_LOCAL_INFO_DESTRUCTOR 	VOST_FSTACK_LOCAL_INFO_DESTRUCTOR_CORE
#  define VOST_FSTACK_LOCAL_INFO_NEW_BAD_ALLOC 	VOST_FSTACK_LOCAL_INFO_NEW_BAD_ALLOC_CORE
#  define VOST_FSTACK_LOCAL_INFO_NEW 			VOST_FSTACK_LOCAL_INFO_NEW_CORE
#  define VOST_PROFILE_INFO_CONSTRUCTOR 		VOST_PROFILE_INFO_CONSTRUCTOR_CORE
#  define VOST_PROFILE_INFO_DESTRUCTOR 			VOST_PROFILE_INFO_DESTRUCTOR_CORE
#else
#  define VOST_FSTACK_LOCAL_INFO_CONSTRUCTOR 	;
#  define VOST_FSTACK_LOCAL_INFO_DESTRUCTOR 	;
#  define VOST_FSTACK_LOCAL_INFO_NEW_BAD_ALLOC 	;
#  define VOST_FSTACK_LOCAL_INFO_NEW 			;
#  define VOST_PROFILE_INFO_CONSTRUCTOR 		;
#  define VOST_PROFILE_INFO_DESTRUCTOR 			;
#endif

#if defined (HOST_PC_INTEL_WIN32)
// We are disabling: "destructor for base class 'Base' is not virtual"
// for: VosT_Fstack_Local_Info and VosT_Profile_Info. 
#pragma warning (disable : 444)       
#endif

class VOS_IMPORT VosT_Fstack_Local_Info
	{
public:
	VosT_Fstack_Local_Info (VosT_Fstack_Static_Info & _op_fstack_static_info,
		unsigned int line_number, VosT_Thread_Local_Data * _op_thread_data_ptr)
		VOST_FSTACK_LOCAL_INFO_CONSTRUCTOR 

	~VosT_Fstack_Local_Info () throw ()
		VOST_FSTACK_LOCAL_INFO_DESTRUCTOR

	/**** THE FOLLOWING FIELDS MUST HAVE THE SAME ORDERING AS THE	***/
	/**** C structure VosT_Fstack_Local_Info_Base					***/
	VosT_uInt64					_op_current_call_number;
	VosT_Fstack_Static_Info &	_op_static_info_ref;
	unsigned int				_op_last_line_passed;
	int							_op_current_fstack_size;

private:
	VosT_Fstack_Local_Info (const VosT_Fstack_Local_Info & dummy);
    VosT_Fstack_Local_Info operator= (const VosT_Fstack_Local_Info &);

	VosT_Thread_Local_Data * 	thread_data_ptr;

#if defined (VOSD_NEW_BAD_ALLOC)
	void * operator new (size_t) throw (VOSD_BAD_ALLOC)
		VOST_FSTACK_LOCAL_INFO_NEW_BAD_ALLOC
#else
	void * operator new (size_t)
		VOST_FSTACK_LOCAL_INFO_NEW
#endif
	/* Not actually used, but here to avoid warnings about missing delete	*/
	/* operator to match the 'new' operator (which will generate an error)	*/
	void operator delete (void * ) throw () {}
	};

#if defined (OPD_SUPPORT_PROFILING)

class VOS_IMPORT VosT_Profile_Info : public VosT_Fstack_Local_Info
	{
public:
	VosT_Profile_Info (VosT_Fstack_Static_Info & _op_fstack_static_info,
		unsigned int line_number, VosT_Thread_Local_Data * _op_thread_data_ptr,
		VosT_Prof_Fundesc **fundesc_pptr)
		VOST_PROFILE_INFO_CONSTRUCTOR

	~VosT_Profile_Info () throw ()
		VOST_PROFILE_INFO_DESTRUCTOR

	private:
		VosT_Profile_Info (const VosT_Profile_Info & dummy);
		VosT_Profile_Info operator= (const VosT_Profile_Info &);

		VosT_Prof_Struct	m_local_profile_struct;
		VosT_Prof_Fundesc * m_local_fundesc_ptr;
	};

#endif

#if defined (HOST_PC_INTEL_WIN32)
#pragma warning (default: 444)       
#endif


/* restart extern C-ness */
extern "C" {
#endif /* defined (__cplusplus) */

#if defined (HOST_PC_INTEL_WIN32)
typedef CRITICAL_SECTION VosT_Mutex_Sitl;
#define Vos_Mutex_Lock_Sitl(mutex_ptr) EnterCriticalSection(mutex_ptr)
#define Vos_Mutex_Unlock_Sitl(mutex_ptr) LeaveCriticalSection(mutex_ptr)
#define Vos_Mutex_Init_Sitl(mutex_ptr) InitializeCriticalSection(mutex_ptr)
#else
typedef pthread_mutex_t VosT_Mutex_Sitl;
#define Vos_Mutex_Lock_Sitl(mutex_ptr) pthread_mutex_lock(mutex_ptr)
#define Vos_Mutex_Unlock_Sitl(mutex_ptr) pthread_mutex_unlock(mutex_ptr)
#define Vos_Mutex_Init_Sitl(mutex_ptr) pthread_mutex_init((mutex_ptr), NULL)
#endif

EXTERN_C_END

/* Undefine the M3_ macros */
#include "m3_undef.h"

#endif /* VOS_HDR_H */


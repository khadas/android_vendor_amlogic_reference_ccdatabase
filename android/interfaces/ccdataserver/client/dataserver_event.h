#ifndef _DATASERVER_EVENT_H_
#define _DATASERVER_EVENT_H_

#include "stdint.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Message event
 * The events are in string format.
 */

/**
 * @brief Event name for the event of ringbuffer overflow
 */
#define ds_event_ringbuffer_overflow             "rb_overflow"


#ifdef __cplusplus
}
#endif

#endif



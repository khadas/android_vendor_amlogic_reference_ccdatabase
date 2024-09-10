#ifndef _DATASERVER_DATA_VBI_H_
#define _DATASERVER_DATA_VBI_H_

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Data of VBI
 */
typedef struct {
    unsigned int vbi_type:8;
    unsigned int field_id:8;
    unsigned int tt_sys:8;
    unsigned int nbytes:16;
    unsigned int line_num:16;
    unsigned char b[42];
} ds_data_vbi_t;

#ifdef __cplusplus
}
#endif

#endif



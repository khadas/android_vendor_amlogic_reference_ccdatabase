
#include <stdio.h>
#include <string.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <linux/types.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>

#include "dataserver_reader_inner.h"

#ifdef LOG_LOGCAT

#define LOG_TAG "ccdataserver"
#include <log/log.h>
#define ds_inf(_fmt_,...) ALOGI("%s:%d "_fmt_, __func__, __LINE__, ##__VA_ARGS__)
#define ds_err(_fmt_,...) ALOGE("%s:%d "_fmt_, __func__, __LINE__, ##__VA_ARGS__)

#else

#define ds_inf(_fmt_,...) printf("I %s:%d "_fmt_"\n", __func__, __LINE__, ##__VA_ARGS__)
#define ds_err(_fmt_,...) printf("E %s:%d "_fmt_"\n", __func__, __LINE__, ##__VA_ARGS__)

#endif


/*struct to*/
struct userdata_meta_info_t {
    uint32_t poc_number;
    /************ flags bit definition ***********
    bit 0:      //used for mpeg2
        1, group start
        0, not group start
    bit 1-2:    //used for mpeg2
        0, extension_and_user_data( 0 )
        1, extension_and_user_data( 1 )
        2, extension_and_user_data( 2 )
    bit 3-6:    //video format
        0,  VFORMAT_MPEG12
        1,  VFORMAT_MPEG4
        2,  VFORMAT_H264
        3,  VFORMAT_MJPEG
        4,  VFORMAT_REAL
        5,  VFORMAT_JPEG
        6,  VFORMAT_VC1
        7,  VFORMAT_AVS
        8,  VFORMAT_SW
        9,  VFORMAT_H264MVC
        10, VFORMAT_H264_4K2K
        11, VFORMAT_HEVC
        12, VFORMAT_H264_ENC
        13, VFORMAT_JPEG_ENC
        14, VFORMAT_VP9
    bit 7-9:    //frame type
        0, Unknown Frame Type
        1, I Frame
        2, B Frame
        3, P Frame
        4, D_Type_MPEG2
    bit 10:  //top_field_first_flag valid
        0: top_field_first_flag is not valid
        1: top_field_first_flag is valid
    bit 11: //top_field_first bit val
    bit 12-13: //picture_struct, used for H264
        0: Invalid
        1: TOP_FIELD_PICTURE
        2: BOT_FIELD_PICTURE
        3: FRAME_PICTURE
    **********************************************/
    uint32_t flags;
    uint32_t vpts;          /*video frame pts*/
    /******************************************
    0: pts is invalid, please use duration to calculate
    1: pts is valid
    ******************************************/
    uint32_t vpts_valid;
    /*duration for frame*/
    uint32_t duration;
    /* how many records left in queue waiting to be read*/
    uint32_t records_in_que;
    unsigned long long priv_data;
    uint64_t vpts_64; /*valid only if version == 2*/
    uint32_t padding_data[2];
};

struct userdata_param_t {
    uint32_t version;
    uint32_t instance_id; /*input, 0~9*/
    uint32_t buf_len; /*input*/
    uint32_t data_size; /*output*/
    void* pbuf_addr; /*reserved*/
    struct userdata_meta_info_t meta_info; /*output*/
    uint8_t  data[0];/*the data*/
};


/*struct from*/
struct userdata_cc_meta_info_t {
	uint32_t poc_number;
	/************ flags bit definition ***********
	bit 0:      //used for mpeg2
	  1, group start
	  0, not group start
	bit 1-2:    //used for mpeg2
	  0, extension_and_user_data( 0 )
	  1, extension_and_user_data( 1 )
	  2, extension_and_user_data( 2 )
	bit 3-6:    //video format
	  0,  VFORMAT_MPEG12
	  1,  VFORMAT_MPEG4
	  2,  VFORMAT_H264
	  3,  VFORMAT_MJPEG
	  4,  VFORMAT_REAL
	  5,  VFORMAT_JPEG
	  6,  VFORMAT_VC1
	  7,  VFORMAT_AVS
	  8,  VFORMAT_SW
	  9,  VFORMAT_H264MVC
	  10, VFORMAT_H264_4K2K
	  11, VFORMAT_HEVC
	  12, VFORMAT_H264_ENC
	  13, VFORMAT_JPEG_ENC
	  14, VFORMAT_VP9
	bit 7-9:    //frame type
	  0, Unknown Frame Type
	  1, I Frame
	  2, B Frame
	  3, P Frame
	  4, D_Type_MPEG2
	bit 10:  //top_field_first_flag valid
	  0: top_field_first_flag is not valid
	  1: top_field_first_flag is valid
	bit 11: //top_field_first bit val
	**********************************************/
	uint32_t flags;
	uint32_t vpts;          /*video frame pts*/
	/******************************************
	0: pts is invalid, please use duration to calculate
	1: pts is valid
	******************************************/
	uint32_t vpts_valid;
	/*duration for frame*/
	uint32_t duration;
	/* how many records left in queue waiting to be read*/
	uint32_t records_in_que;
	unsigned long long priv_data;
	uint64_t vpts_64; /*valid only if version == 2*/
	uint32_t padding_data[2];
	uint8_t cc_meta_data_ext[0];  /* dynamically alloc for additional info*/
};

struct v4l_meta_info_t {
    uint32_t v4l_meta_type;         /* type of v4l_meta_info*/
    uint8_t  v4l_meta_data_ext[0];  /* dynamically alloc for additional info*/
};

enum v4l_stream_meta_type {
    V4L_STREAM_CC_INFO = 0,
    V4L_STREAM_INFO_MAX = 1,
};

/**
* v4l_stream_common_s - structure used for v4l stream mode data information
*/
struct v4l_stream_common_s {
    __u32 version;    /* version number of the interface*/
    __u32 instance_id; /* id of current instance*/
    __u32 meta_type;  /* type of the current meta data*/
    __u32 meta_data_ext_size;   /* count of meta data ext size, such as count of cc_meta_data.cc_meta_data_ext[]*/
    __u32 data_size;   /* count of raw userdata, count of data[]*/
    union {
        struct userdata_cc_meta_info_t cc_meta_data;         /*cc meta_data */
        struct v4l_meta_info_t         v4l_meta_data;        /* for future extension */
        uint32_t  meta_data_reserved[128];                   /* for future extension */
    }; // meta data
    uint8_t data[0];     /* dynamically alloc for additional user data or raw datadata*/
};

enum media_message_type {
    MEDIA_MESSAGE_TYPE_INVALID    = 0,
    MEDIA_VDEC_CONNECTED          = (1 << 0),  // 0001
    MEDIA_VIDEO_FIRST_OUT_FRAME_INFO   = (1 << 1),// 0010
    MEDIA_VIDEO_INPUT_INFO       = (1 << 2),  // 0100
    MEDIA_VIDEO_OUTPUT_INFO      = (1 << 3),  // 1000
    MEDIA_VIDEO_STATISTIC_INFO   = (1 << 4),  // 10000
    MEDIA_VIDEO_ERROR_EVENT      = (1 << 5),   // 100000
    MEDIA_VIDEO_METRICS_FRAME_DECODED_INFO    = (1 << 6),	// 1000000
    MEDIA_VIDEO_METRICS_FRAME_TOGGLE_INFO     = (1 << 7),	// 10000000
    MEDIA_VIDEO_METRICS_FRAME_SIGNAFENCE_INFO = (1 << 8),	// 1 0000 0000
    MEDIA_VIDEO_CC_INFO = (1 << 9)	// 10 0000 0000
};

enum mp_role_e {
    MP_ROLE_INVALID,
    MP_ROLE_PRODUCER,
    MP_ROLE_CONSUMER,
} mp_role_e;

/*
 * size
 * the buf size value of ptr
 * ptr
 * the buffer data ptr.
 */
struct cc_buffer_info {
    uint32_t size;
    long long ptr;
};

struct aml_buffer_info {
    uint32_t message_type;
    union {
        struct cc_buffer_info buf_info;
    } data;
};
/*
 * size
 * the buf size value of ptr
 * ptr
 * the buffer data ptr.
 */
struct buffer_info {
    uint32_t size;
    void *ptr;
};

#define MEDIAPROXY_MAGIC 'm'
#define MEDIAPROXY_CONNECT           _IOW(MEDIAPROXY_MAGIC, 0, int)
#define MEDIAPROXY_DISCONNECT        _IOW(MEDIAPROXY_MAGIC, 1, int)
#define MEDIAPROXY_SUBSCRIBE         _IOW(MEDIAPROXY_MAGIC, 3, int)
#define MEDIAPROXY_SET_FIFO_LEN      _IOW(MEDIAPROXY_MAGIC, 4, int)
#define MEDIAPROXY_SET_VDEC_ID       _IOW(MEDIAPROXY_MAGIC, 5, int)
#define MEDIAPROXY_INJECT_BUF_INFO   _IOW(MEDIAPROXY_MAGIC, 6, struct aml_buffer_info)
#define MEDIAPROXY_GET_BUF_INFO      _IOWR(MEDIAPROXY_MAGIC, 7, struct aml_buffer_info)

#define POLL_TIMEOUT 100

static void v4linfo_to_udparam(struct v4l_stream_common_s *v4l_info, struct userdata_param_t *pudp)
{
    memset(pudp, 0, sizeof(struct userdata_param_t));

    pudp->version = v4l_info->version;
    pudp->instance_id = v4l_info->instance_id;
    pudp->data_size = v4l_info->data_size;

    struct userdata_meta_info_t *udp_meta = &pudp->meta_info;
    struct userdata_cc_meta_info_t *v4l_meta = &v4l_info->cc_meta_data;

    *udp_meta = *(struct userdata_meta_info_t *)v4l_meta;
}

static void *ds_userdata_mediaproxy_read_task(void *args)
{
    reader_inst_t *inst = (reader_inst_t *)args;

    ds_inf("mp userdata read task started");

    int len = 64;
    if (ioctl(inst->fd, MEDIAPROXY_SET_FIFO_LEN, &len) < 0) {
        ds_err("Failed to set fifo len %d", len);
    }

    int msgType = MEDIA_VIDEO_CC_INFO;
    if (ioctl(inst->fd, MEDIAPROXY_SUBSCRIBE, &msgType) < 0) {
        ds_err("Failed to subscribe msg type %x", msgType);
    }

    int role = MP_ROLE_CONSUMER;
    if (ioctl(inst->fd, MEDIAPROXY_CONNECT, &role) < 0) {
        ds_err("Failed to connect mediaproxy");
    }

    int vid = inst->priv;
    ds_inf("set vdec id:%d", vid);
    if (ioctl(inst->fd, MEDIAPROXY_SET_VDEC_ID, &vid) < 0) {
        ds_err("Failed to set vid %d", vid);
    }

    int buf_size = 6 * 1024;
    void *buf_ptr = malloc(buf_size);

    if (!buf_ptr) {
        ds_err("no memory for reader, size:%x", buf_size);
    }

    struct aml_buffer_info buf;

    buf.message_type = MEDIA_VIDEO_CC_INFO;
    buf.data.buf_info.size = buf_size;
    buf.data.buf_info.ptr = (long long)buf_ptr;

    //struct v4l_stream_common_s *vs = (struct v4l_stream_common_s *)buf_ptr;
    //vs->instance_id = (uint32_t)inst->priv;

	struct userdata_param_t udp;
	struct userdata_param_t *pudp = &udp;

    while (inst->running) {

        struct pollfd pfd[2];
        int ret;

        pfd[0].fd = inst->fd;
        pfd[1].fd = inst->evtfd;
        pfd[0].events = pfd[1].events = POLLIN | POLLERR;

        ret = poll(pfd, 2, POLL_TIMEOUT);

        if (!inst->running || ret <= 0 || !(pfd[0].events & POLLIN))
            continue;

        do {
            buf.data.buf_info.size = buf_size;
            ret = ioctl(inst->fd, MEDIAPROXY_GET_BUF_INFO, &buf);

            if (ret < 0) {
                ds_err("mp ioctl READ fail, err(%d/%s)", errno, strerror(errno));
                continue;
            }

            struct v4l_stream_common_s *v4l_info =
                    (struct v4l_stream_common_s *)buf.data.buf_info.ptr;
            void *pdata = &v4l_info->data[0];

            /*
            ds_inf("v4l: ver:%d, inst:%d, type:%d, data_size:%#x, sizeof(v4l_s):%#x",
                v4l_info->version,
                v4l_info->instance_id,
                v4l_info->meta_type,
                v4l_info->data_size,
                sizeof(struct v4l_stream_common_s));
            */

            if (v4l_info->meta_type != V4L_STREAM_CC_INFO
					|| v4l_info->data_size <= 0)
                continue;

            v4linfo_to_udparam(v4l_info, pudp);

            /*callback the data*/
            {
                ds_data_callback_t *cb;

                pthread_mutex_lock(&inst->callback_list_lock);

                /*move the waiting callbacks to main list*/
                if (!list_empty(&inst->callback_wait_list)) {
                    struct list_head *pos, *tmp;
                    list_for_each_safe(pos, tmp, &inst->callback_wait_list) {
                        list_del(pos);
                        list_add_tail(pos, &inst->callback_list);
                    }
                }

                list_for_each_entry(cb, &inst->callback_list, head) {
                    cb->fn.data_cb((uint8_t *)pudp, sizeof(struct userdata_param_t), cb->priv);
                    cb->fn.data_cb(pdata, pudp->data_size, cb->priv);
                    cb->fn.ready_cb(1/*blk mode*/, sizeof(struct userdata_param_t) + pudp->data_size, cb->priv);
                    ds_inf("userdata: %zd+%d", sizeof(struct userdata_param_t), pudp->data_size);
                }

                pthread_mutex_unlock(&inst->callback_list_lock);
            }

        } while (0/*user_para_info.meta_info.records_in_que > 1*/);
    }

    free(buf_ptr);

    ds_inf("mp userdata read task exit");

    return 0;
}

static int ds_userdata_mediaproxy_set(reader_inst_t *inst, const char *settings)
{
    (void)inst;

    int ret = 0;

    char *set = "src_para_userdata_vid";
    int len = strlen(set);

    if (!settings)
        return ret;

    if (strncmp(settings, set, len) == 0) {
        int vid = 1;
        if (sscanf(settings, "%*s %d", &vid) == 1) {
            ds_inf("userdata vid set:%d", vid);
            inst->priv = vid;
        } else {
            ds_err("userdata vid set fail");
            ret = -1;
        }
    }
    return ret;
}

static int ds_userdata_mediaproxy_close(reader_inst_t *inst)
{
    int role = MP_ROLE_CONSUMER;
    if (ioctl(inst->fd, MEDIAPROXY_DISCONNECT, &role) < 0) {
        ds_err("Failed to disconnect mediaproxy");
    }
    return 0;
}

static ds_reader_t userdata_mediaproxy_reader = {
    .task = ds_userdata_mediaproxy_read_task,
    .set = ds_userdata_mediaproxy_set,
    .close = ds_userdata_mediaproxy_close,
};

static ds_reader_t* ds_userdata_mediaproxy_reader_check(const char *devname)
{
    if (strcmp(devname, "/dev/mediaproxy") == 0)
        return &userdata_mediaproxy_reader;
    return NULL;
}

REG_DS_READER(ds_userdata_mediaproxy_reader_check);



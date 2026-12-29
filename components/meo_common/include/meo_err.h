#pragma once

typedef enum {
    MEO_OK = 0,
    MEO_ERR_FAILED,
    MEO_ERR_INVALID_ARG,
    MEO_ERR_INVALID_STATE,
    MEO_ERR_NOT_CONNECTED,
    MEO_ERR_NOT_FOUND,
    MEO_ERR_NO_MEM,
    MEO_ERR_TIMEOUT,
} meo_err_t;

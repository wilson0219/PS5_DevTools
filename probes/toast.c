// A system notification from a payload: shows over the home screen and titles.
#include "common.h"
typedef struct { int type; int req_id; int priority; int msg_id; int target_id; int user_id; int unk1; int unk2; int app_id; int error_num; int unk3; char use_icon_image_uri; char message[1024]; char icon_uri[1024]; char unk[1024]; } notify_request_t;
int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);
int main(void)
{
    g_log = fopen("/data/devtools-probe.log", "w");
    notify_request_t req;
    memset(&req, 0, sizeof req);
    snprintf(req.message, sizeof req.message, "PS5 DevTools: test notification\nA crash report would look like this");
    say("notify: %d", sceKernelSendNotificationRequest(0, &req, sizeof req, 0));
    return 0;
}

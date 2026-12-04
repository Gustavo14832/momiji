// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
// Compile the private queue and parser into this host-only test executable.
#include "../lib/src/remote/holepunch.c"
#include <munit.h>

static void enqueue_ack(Session *session, int request_id)
{
    char envelope[256];
    snprintf(envelope, sizeof(envelope),
        "{\"body\":{\"data\":{\"sessionMessage\":{\"payload\":"
        "\"body={\\\"action\\\":\\\"RESULT\\\",\\\"reqId\\\":%d,\\\"error\\\":0,\\\"connRequest\\\":{}}\"}}}}",
        request_id);
    json_object *json = json_tokener_parse(envelope);
    munit_assert_not_null(json);
    Notification *notif = newNotification(NOTIFICATION_TYPE_SESSION_MESSAGE_CREATED, json, NULL, 0);
    munit_assert_not_null(notif);
    enqueueNq(session->ws_notification_queue, notif);
}

int main(void)
{
    Session session = {0};
    session.ws_notification_queue = createNq();
    munit_assert_not_null(session.ws_notification_queue);
    munit_assert_int(chiaki_mutex_init(&session.notif_mutex, false), ==, CHIAKI_ERR_SUCCESS);
    munit_assert_int(chiaki_mutex_init(&session.stop_mutex, false), ==, CHIAKI_ERR_SUCCESS);
    munit_assert_int(chiaki_cond_init(&session.notif_cond), ==, CHIAKI_ERR_SUCCESS);

    enqueue_ack(&session, 18);
    enqueue_ack(&session, 19);
    uint64_t deadline = chiaki_time_now_monotonic_ms() + 1000;
    munit_assert_int(wait_for_session_message_ack(&session, 19, deadline), ==, CHIAKI_ERR_SUCCESS);
    munit_assert_null(session.ws_notification_queue->front);

    Notification *notif;
    session.main_should_stop = true;
    munit_assert_int(wait_for_notification(&session, &notif, UINT16_MAX, deadline), ==, CHIAKI_ERR_CANCELED);
    munit_assert_null(notif);

    enqueue_ack(&session, 20);
    munit_assert_int(wait_for_session_message_ack(&session, 20, 0), ==, CHIAKI_ERR_TIMEOUT);
    session.notifications_closed = true;
    munit_assert_int(wait_for_session_message_ack(&session, 20, deadline), ==, CHIAKI_ERR_SUCCESS);
    munit_assert_int(wait_for_session_message_ack(&session, 21, deadline), ==, CHIAKI_ERR_DISCONNECTED);
    munit_assert_null(session.ws_notification_queue->rear);

    chiaki_cond_fini(&session.notif_cond);
    chiaki_mutex_fini(&session.stop_mutex);
    chiaki_mutex_fini(&session.notif_mutex);
    free(session.ws_notification_queue);
    puts("PSN notification queue: stale ACK, cancellation, deadline, final queued ACK and closed transport passed");
    return 0;
}

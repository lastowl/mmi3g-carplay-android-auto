/* SPDX-License-Identifier: GPL-3.0-only
 * Looks on our release page for a newer version and fetches it into FOLDER/mmi3g-update.bin, through the proxy on 127.0.0.1 that
 * gives the phone's internet. Nothing is installed here. A fetch that was cut goes on where it stopped, also in a later drive.
 * Who the server is, is not checked: there is no list of authorities on the MMI and its clock may be wrong. It does not need to be,
 * because the file's own signature is (update_check.h). Nothing about the car or its owner is sent. */
#ifndef MMI_UPDATE_FETCH_H
#define MMI_UPDATE_FETCH_H
#define UPDATE_HOST "github.com"
#ifndef UPDATE_PATH
#define UPDATE_PATH "/lastowl/mmi3g-carplay-android-auto/releases/latest/download/mmi3g-update.bin"
#endif
enum update_got {UPDATE_FETCHED=0,UPDATE_NOTHING_NEWER=1,UPDATE_LATER=2,UPDATE_BAD=3};
#endif
enum update_got update_fetch(unsigned proxy_port,const char *folder,const char *version_now,const unsigned char key[32]);

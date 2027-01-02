/* SPDX-License-Identifier: GPL-3.0-only
 * One file holds a whole update: "MMIUPD1\n", the length of the list (4 bytes, high first), an Ed25519 signature over the list,
 * the list (version, then SHA-512, size and name of every file), and the files one after the other in that order.
 * The signature is made with the project's own key, so it does not matter where the file came from. All return 0 for good. */
#ifndef MMI_UPDATE_CHECK_H
#define MMI_UPDATE_CHECK_H
#define UPDATE_HEAD 76
#define UPDATE_LIST 65536
extern const unsigned char update_key[32];
int update_info(const char *file,const unsigned char key[32],char version[24],const char **why);   /* the list only: quick */
int update_unpack(const char *file,const unsigned char key[32],const char *folder,char version[24],const char **why); /* into an empty folder; every file checked */
int update_start(const char *file,const unsigned char key[32],char version[24],unsigned long *list_end,unsigned long *whole,const char **why); /* of a file that is still being fetched: the list is there and good */
int update_whole(const char *file,const unsigned char key[32],char version[24],const char **why);  /* every file checked, nothing written */
int update_newer(const char *a,const char *b);   /* 1 = version a is newer than b */
#endif

#ifndef FILE_OPS_H
#define FILE_OPS_H

/* Built-in: mylink source target */
int cmd_mylink(int argc, char *const *argv);

/* Built-in: mysymlink target link_name */
int cmd_mysymlink(int argc, char *const *argv);

/* Built-in: myreadlink link_name */
int cmd_myreadlink(int argc, char *const *argv);

/* Built-in: mychmod mode file */
int cmd_mychmod(int argc, char *const *argv);

/* Built-in: myumask mask */
int cmd_myumask(int argc, char *const *argv);

/* Built-in: myunlink file */
int cmd_myunlink(int argc, char *const *argv);

#endif

// SPDX-License-Identifier: GPL-2.0-or-later
#define _DEFAULT_SOURCE
#include <gtk/gtk.h>
#include <crypt.h>
#include <pwd.h>
#include <shadow.h>
#include <grp.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static GtkWidget *window, *user, *password, *message;

static void login_clicked(GtkWidget *widget, gpointer data) {
    (void)widget; (void)data;
    const char *name = gtk_entry_get_text(GTK_ENTRY(user));
    const char *pass = gtk_entry_get_text(GTK_ENTRY(password));
    struct passwd *account = getpwnam(name);
    const char *hash = account ? account->pw_passwd : NULL;
    if (hash && !strcmp(hash, "x")) {
        struct spwd *shadow = getspnam(name);
        hash = shadow ? shadow->sp_pwdp : NULL;
    }
    int allowed = 0;
    if (hash && hash[0] != '!') {
        if (!*hash || (!strcmp(name, "root") && !strcmp(hash, "*"))) allowed = !*pass;
        else if (hash[0] != '*') { char *check = crypt(pass, hash); allowed = check && !strcmp(check, hash); }
    }
    if (!allowed || !account || !strcmp(account->pw_shell, "/usr/sbin/nologin") ||
        !strcmp(account->pw_shell, "/bin/false")) {
        gtk_label_set_text(GTK_LABEL(message), "Unable to log in. Check your account and password.");
        gtk_entry_set_text(GTK_ENTRY(password), "");
        return;
    }
    char *home = g_strdup(account->pw_dir), *shell = g_strdup(account->pw_shell);
    char *username = g_strdup(account->pw_name);
    uid_t uid = account->pw_uid; gid_t gid = account->pw_gid;
    /* A GTK process is multi-threaded, and execve cannot replace a process
       that has more than one thread. Start the session in a fresh child,
       where identity changes and exec run single-threaded. */
    pid_t child = fork();
    if (child < 0) {
        gtk_label_set_text(GTK_LABEL(message), "Unable to start XFCE.");
        g_free(home); g_free(shell); g_free(username); return;
    }
    if (child == 0) {
        if (geteuid() == 0 && (uid != getuid() || gid != getgid())) {
            gid_t groups[1] = {gid};
            if (setgroups(1, groups) || setgid(gid) || setuid(uid)) _exit(126);
        }
        if (getuid() != uid || chdir(home)) _exit(126);
        setenv("HOME", home, 1); setenv("USER", username, 1); setenv("LOGNAME", username, 1);
        setenv("SHELL", shell, 1);
        execl("/opt/xfce/bin/sf-xfce-session", "sf-xfce-session", (char *)NULL);
        _exit(127);
    }
    g_free(home); g_free(shell); g_free(username);
    gtk_widget_hide(window);
    while (gtk_events_pending()) gtk_main_iteration();
    /* Keep serving the X connection while the session runs; xstart watches
       this process and stops the desktop when it exits. */
    int status = 0;
    while (!waitpid(child, &status, WNOHANG)) {
        while (gtk_events_pending()) gtk_main_iteration();
        g_usleep(100000);
    }
    gtk_main_quit();
}

int main(int argc, char **argv) {
    gtk_init(&argc, &argv);
    window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "SF Login");
    gtk_window_set_default_size(GTK_WINDOW(window), 440, 340);
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER_ALWAYS);
    gtk_window_set_resizable(GTK_WINDOW(window), FALSE);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_container_set_border_width(GTK_CONTAINER(box), 32);
    gtk_container_add(GTK_CONTAINER(window), box);
    GtkWidget *title = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(title), "<span size='24000' weight='bold'>SFOS</span>\nSign in to your desktop");
    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);
    user = gtk_entry_new(); password = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(user), "Username");
    gtk_entry_set_text(GTK_ENTRY(user), "root");
    gtk_entry_set_placeholder_text(GTK_ENTRY(password), "Password (leave empty if not set)");
    gtk_entry_set_visibility(GTK_ENTRY(password), FALSE);
    gtk_box_pack_start(GTK_BOX(box), user, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), password, FALSE, FALSE, 0);
    GtkWidget *button = gtk_button_new_with_label("Login");
    gtk_widget_set_can_default(button, TRUE);
    gtk_widget_grab_default(button);
    gtk_box_pack_start(GTK_BOX(box), button, FALSE, FALSE, 0);
    message = gtk_label_new("");
    gtk_label_set_line_wrap(GTK_LABEL(message), TRUE);
    gtk_box_pack_start(GTK_BOX(box), message, FALSE, FALSE, 0);
    g_signal_connect(button, "clicked", G_CALLBACK(login_clicked), NULL);
    g_signal_connect(password, "activate", G_CALLBACK(login_clicked), NULL);
    g_signal_connect(user, "activate", G_CALLBACK(login_clicked), NULL);
    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    gtk_widget_show_all(window);
    gtk_widget_grab_focus(user);
    gtk_main();
    return 0;
}

// Read only the controls used by goodluckOS volstep.sh. No mixer writes.
#include <fcntl.h>
#include <poll.h>
#include <sound/asound.h>
#include <sys/ioctl.h>
#include <unistd.h>

struct Volume { int fd, level; long low, high; };

static int percentage(long value, long low, long high, bool enabled) {
    if (high<=low || value<low || value>high) return -1;
    return enabled ? (int)(((value-low)*100 + (high-low)/2)/(high-low)) : 0;
}

static struct snd_ctl_elem_id control(const char *name) {
    struct snd_ctl_elem_id id={.iface=SNDRV_CTL_ELEM_IFACE_MIXER};
    snprintf((char *)id.name, sizeof id.name, "Headphone Playback %s", name);
    return id;
}

static int read_level(struct Volume *v) {
    struct snd_ctl_elem_value vol={.id=control("Volume")}, sw={.id=control("Switch")};
    if (ioctl(v->fd,SNDRV_CTL_IOCTL_ELEM_READ,&vol)<0 ||
        ioctl(v->fd,SNDRV_CTL_IOCTL_ELEM_READ,&sw)<0) return -1;
    return percentage(vol.value.integer.value[0],v->low,v->high,sw.value.integer.value[0]!=0);
}

static struct Volume mixer(void) {
    struct Volume v={.fd=open("/dev/snd/controlC0",O_RDONLY|O_NONBLOCK),.level=-1};
    if (v.fd<0) return v;
    struct snd_ctl_elem_info info={.id=control("Volume")};
    int subscribe=1;
    if (!ioctl(v.fd,SNDRV_CTL_IOCTL_ELEM_INFO,&info) && info.type==SNDRV_CTL_ELEM_TYPE_INTEGER &&
        !ioctl(v.fd,SNDRV_CTL_IOCTL_SUBSCRIBE_EVENTS,&subscribe)) {
        v.low=info.value.integer.min;
        v.high=info.value.integer.max;
        v.level=read_level(&v);
    }
    if (v.level<0) { close(v.fd); v.fd=-1; }
    return v;
}

static bool changed(struct Volume *v) {
    struct snd_ctl_event event;
    if (v->fd<0 || read(v->fd,&event,sizeof event)!=sizeof event) return false;
    while (read(v->fd,&event,sizeof event)==sizeof event) {}
    int level=read_level(v);
    if (level<0 || v->level==level) return false;
    v->level=level;
    return true;
}

// The only output to RetroArch is a local SHOW_MSG on a private pipe.
// Watch the pipe for closure so normal emulator exit also releases the helper.
#ifndef BW_CAMPAIGN_MIXER
static int messages(bool probe) {
    struct Volume v=mixer();
    if (v.fd<0) return 1;
    if (probe) {
        printf("Volume %d%%\n",v.level);
        close(v.fd);
        return 0;
    }
    struct pollfd fds[]={{v.fd,POLLIN,0},{STDOUT_FILENO,0,0}};
    while (poll(fds,2,-1)>0 && !fds[1].revents && (fds[0].revents&POLLIN)) {
        if (!changed(&v)) continue;
        if (v.level) printf("SHOW_MSG Volume  %d%%\n",v.level);
        else puts("SHOW_MSG Volume  MUTED");
        if (fflush(stdout)) break;
    }
    close(v.fd);
    return 0;
}
#endif

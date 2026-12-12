"""Generate Sugarbelle's telephone, CCTV, factory and foley sounds at 48 kHz."""
from pathlib import Path
import numpy as np
from scipy.signal import butter, sosfilt
from scipy.io.wavfile import write

root = Path(__file__).resolve().parent
rng = np.random.default_rng(19941013)
rate = 48000


def seconds(length):
    return np.arange(int(rate * length)) / rate


def tone(t, hz):
    return np.sin(2 * np.pi * hz * t)


def noise(t, low, high):
    y = sosfilt(butter(3, [low, high], fs=rate, btype='bandpass', output='sos'), rng.normal(size=t.size))
    return y / y.std()


def burst(t, start, decay, attack=.001):
    u = np.maximum(t - start, 0)
    return (1 - np.exp(-u / attack)) * np.exp(-u / decay)


def save(name, y, peak=-10):
    y = y.copy()
    y[:96] *= np.linspace(0, 1, 96)
    y[-480:] *= np.linspace(1, 0, 480)
    y *= 10**(peak / 20) / np.max(abs(y))
    write(root / ('SFX_' + name + '.wav'), rate, np.round(32767 * y).astype('<i2'))


def thump(t, at, pitch):
    return burst(t, at, .028) * (tone(t-at, pitch) + .35*noise(t, 140, 680)) + .46*burst(t, at, .007)*noise(t, 800, 4900)


# Alternating sprung steel gongs, with uneven clapper strikes.
t = seconds(2.38)
bell = np.zeros_like(t)
for i in range(31):
    u = t - i / 16 + rng.uniform(-.002, .002)
    hz = (863, 1117)[i % 2]
    bell += burst(u, 0, .18, .0005) * (tone(u, hz) + .42*tone(u, hz*1.42) + .15*tone(u, hz*2.71))
    bell += .26*burst(u, 0, .012)*noise(t, 800, 4600)
save('PhoneRing', bell, -14)
t = seconds(6)
save('Ringback', (tone(t, 440)+tone(t, 480))*np.clip((2-t)*50, 0, 1)*np.minimum(t*60, 1), -24)
t = seconds(.52)
save('PhonePickup', thump(t, .01, 248) + .48*thump(t, .069, 503) + burst(t, .054, .12)*noise(t, 380, 3550)*.13)
save('PhoneHangup', .56*thump(t, .005, 395) + thump(t, .051, 163) + .32*thump(t, .095, 258))
save('CamSwitch', burst(t, .005, .021)*noise(t, 270, 6800) + .45*thump(t, .012, 155), -16)
save('MicOn', burst(t, .001, .017)*tone(t, 830) + .3*thump(t, .001, 290), -22)
save('Latch', thump(t, .01, 505) + .7*thump(t, .113, 221) + .3*burst(t, .12, .072)*tone(t, 1032))
save('Step', thump(t, .01, 102) + .28*thump(t, .07, 167) + .07*noise(t, 450, 1800)*burst(t, .02, .1), -18)
save('Keypad', (tone(t, 880)*burst(t, .01, .075) + tone(t, 1320)*burst(t, .14, .12)), -17)
save('Deny', np.tanh(3*(tone(t, 115)+tone(t, 173)))*np.clip((.38-t)*20, 0, 1), -22)
t = seconds(2.9)
save('FireWhoosh', (noise(t, 66, 340) + .38*noise(t, 260, 1700))*burst(t, .01, .68, .22), -8)
save('Steam', noise(t, 500, 4000)*burst(t, .02, .55, .06), -15)
save('Shutter', noise(t, 100, 520)*(.15+.04*tone(t, 7))*np.clip((2.45-t)*8, 0, 1) + .3*tone(t, 79)*burst(t, 0, 1.1,.15) + thump(t, 2.4, 108))
t = seconds(32)
air = noise(t, 60, 240)*(.36+.06*tone(t, .125)) + .08*noise(t, 650, 3000)
hum = tone(t, 60)*.58 + tone(t, 120)*.28 + tone(t, 177)*.12
# No tick or clunk on the loop boundary.
save('HellBooth', (air+hum)*np.minimum(1, np.minimum(t, 32-t)*2), -22)

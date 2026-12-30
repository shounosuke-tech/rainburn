"""飛んでいるオーメンの玉。原点は真ん中、前が X (cm)。半径 25 cm の当たりと同じ大きさ。

見分ける形: 赤く光る玉を、大きく割れた黒い殻が包む。どこから見ても丸く、割れ目から光が漏れる。
"""


def build(a):
    heart = a.ball((0, 0, 0), 22.6, "Light", 40)
    shell = a.ball((0, 0, 0), 24.8, "Shell", 48)
    # 割れ目: 太さの違う板で、玉を貫いて切る
    for thick, yaw, pitch, roll in ((9.0, 0, 90, 0), (7.0, 20, 24, 0), (6.0, 100, 58, 0), (6.5, 160, -38, 10), (4.5, 60, -70, 0)):
        shell.cut(a.box((0, 0, 0), (60, 60, thick), "Shell").moved((0, 0, 0), yaw=yaw, pitch=pitch, roll=roll))
    return {"Body": [heart, shell]}

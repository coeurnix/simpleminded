"""Compile the storyboard into the three loose-file CEF pages."""
from pathlib import Path
import json

source = Path(__file__).resolve()
folder = source.parents[3] / 'Content/Cinematics'
template = source.with_name('cinema.html').read_text(encoding='utf8')
opening = [[0,'fuel',1.12,1.08],[.5,'match',1.01,1.15,39,31],[4,'fire',1.18,1,45,74]]
films = {
 'Intro': [[0,'line',1,1.13,75,44],[1.65,'pour',1.03,1.19,43,61],
           [6,'empty',1.19,1.01,51,62],[11,'walk',1.01,1.44,50,10],
           [16.7,'file',1,1.12,50,25],[19,'tour',1,1.09,62,35],[24.5,'sleep',1.14,1,37,29],
           [27,'snap',1.09,1,71,20],[30.75,'mill',1.15,1,55,20],
           [33.42,'fuel',1,1.12,50,53],[37.7,'sleep',1.2,1.29,37,31],
           [40,'booth',1.8,1.3,50,36],[44,'booth',1,1.075,73,65],[50]],
 'Ending_Win': opening+[[9,'spray',1.08,1,51,30],[17,'rescue',1,1.12,51,0],
                        [25,'grace',1.04,1.22,51,25],[32,'portal',1,1.18,76,36],[37]],
 'Ending_Lose': opening+[[9,'dawn',1.23,1,51,26],[17,'judge',1,1.28,50,30],
                         [22,'glare',1.095,1,50,34],[24,'glass',1.05,1.18,51,65],
                         [26.5,'pour',1.13,1.32,44,61],[30]]
}
for name,cuts in films.items():
    target = folder / name
    for _,plate,*_ in cuts[:-1]:
        assert (target / (plate+'.svg')).is_file(), plate
    (target/'index.html').write_text(template.replace('CUTS',json.dumps(cuts)),encoding='utf8')


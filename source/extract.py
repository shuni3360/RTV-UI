from pathlib import Path
s=Path('core-src/maplist/map_lister.cpp').read_text()
t=Path('core-src/maplist/map_tiers.cpp').read_text()
def cut(a,b):return s[s.index(a):s.index(b,s.index(a))]
Path('reader.inc').write_text(t[t.index('static int AnnotationTier'):t.index('bool RTV_TiersShown()')]+cut('bool MapLister::ParseLine','void MapLister::LoadForMap')+cut('static void MakeNameUnique','int MapLister::Reload'))

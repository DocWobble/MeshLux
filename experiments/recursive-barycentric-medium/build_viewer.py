"""Build the offline visualizer from independently decodable RBLC files."""
import base64,json,pathlib
from geometric_medium import GeometricMedium,sample_solid
root=pathlib.Path(__file__).parent
names=['sphere','torus','overlap','shell','linked','cube']
scenes={}
for n in names:
    voxels=sample_solid(n)
    medium=GeometricMedium.from_voxels(voxels)
    scenes[n]={
        'name':{'sphere':'Voxelized sphere','torus':'Torus','overlap':'Two perfectly overlapping projections','shell':'Enclosed cavity','linked':'Interlocked toroidal geometries','cube':'Solid block'}[n],
        'payload':base64.b64encode(medium.to_bytes()).decode('ascii'),
        'expectedVoxels':len(voxels),
        'expectedFaces':len(medium.face_set()),
        'description':{
        'sphere':'A curved boundary assembled from a six-direction cubical adjacency field.',
        'torus':'A hole through the surface without a special torus primitive.',
        'overlap':'Two disjoint 3D cubes occupy identical projected hexagons; only their recursive depth patterns distinguish them.',
        'shell':'A sealed cavity. The two boundary sheets derive from occupancy, without component anchors.',
        'linked':'A more complicated superposition of two orthogonally oriented toroidal structures.',
        'cube':'Uniform regions collapse into coarse triangles; subdivision is necessary only where geometry changes.'
        }[n]
    }
template=(root/'viewer.template.html').read_text()
result=template.replace('__SCENE_PAYLOAD__',json.dumps(scenes,separators=(',',':')))
(root/'index.html').write_text(result)
print('Built',root/'index.html', 'size',len(result),'embedded bytes',sum(len(v['payload']) for v in scenes.values()))

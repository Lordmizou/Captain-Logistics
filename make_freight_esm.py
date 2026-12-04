"""Generate original inventory-only freight records. No DU Overtime assets or records copied.
Starfield master only. Seventeen MISC records, no overrides or scripts. Validate in SF1Edit before play.
"""
from pathlib import Path
import struct as s
root=Path(__file__).parent
p=root/'addon'/'CaptainLogistics.esm'
p.parent.mkdir(parents=True, exist_ok=True)
def sub(tag,b): return tag.encode()+s.pack('<H',len(b))+b
def z(tag,v): return sub(tag,v.encode('ascii')+b'\0')
def rec(tag,flags,form,data):return s.pack('<4sIIIII',tag.encode(),len(data),flags,form,0,0x240)+data
items=[('CL_FreightMedical','Contract Freight - Medical Supplies',1.),('CL_FreightBroadcast','Contract Freight - Broadcast Nodes',1.),('CL_FreightIndustrial','Contract Freight - Industrial Components',1.),('CL_Manifest','Freight Manifest [internal - do not move]',0.),('CL_Deliveries','Freight Delivery Record [internal - do not move]',0.)]
# Append independent slot inventory forms; the original five records are identical.
for slot in range(2,5):
    base=items[:3]
    items.extend((eid+f'_Slot{slot}',name+f' [Shipment {slot}]',mass) for eid,name,mass in base)
    items.append((f'CL_Manifest_Slot{slot}',f'Freight Manifest {slot} [internal - do not move]',0.))
records=[]
for i,(eid,name,mass) in enumerate(items):
    # Vanilla static crate/slate model paths, not included or redistributed.
    data=z('EDID',eid)+sub('OBND',s.pack('<6f',-.1,-.1,0.,.1,.1,.15))+sub('ODTY',s.pack('<I',0))+z('FULL',name)+z('MODL',r'SetDressing\SuppliesCrates\supplies_generic01.nif' if mass else r'Items\DataSlate\DataSlate01.nif')+sub('DATA',s.pack('<If',0,mass))
    records.append(rec('MISC',0,0x01000800+i,data))
body=b''.join(records)
head=sub('HEDR',s.pack('<fII',.96,len(records)+1,0x800+len(records)))+z('CNAM','Captain Logistics')+z('SNAM','Original freight inventory and save-native manifest records.')+z('MAST','Starfield.esm')+z('BNAM','Main')+sub('INCC',s.pack('<I',0))
p.write_bytes(rec('TES4',1,0,head)+s.pack('<4sI4sIII',b'GRUP',24+len(body),b'MISC',0,0,0)+body)
# Independent structural verification of counts, local IDs and weight fields.
b=p.read_bytes();off=24+s.unpack_from('<I',b,4)[0];assert b[off:off+4]==b'GRUP';assert s.unpack_from('<I',b,off+4)[0]+off==len(b);off+=24
for i,(_,_,mass) in enumerate(items):
    sig,n,flags,form,rev,ver=s.unpack_from('<4sIIIII',b,off);assert sig==b'MISC' and form==0x01000800+i and not flags and ver==0x240
    end=off+24+n;pos=off+24;fields={}
    while pos<end:
        tag,size=s.unpack_from('<4sH',b,pos);pos+=6;assert pos+size<=end;fields[tag]=b[pos:pos+size];pos+=size
    assert pos==end and s.unpack('<If',fields[b'DATA'])==(0,mass);off=end
assert off==len(b)
print(f'Validated {len(items)} MISC records, {len(b)} bytes, master only Starfield.esm.')

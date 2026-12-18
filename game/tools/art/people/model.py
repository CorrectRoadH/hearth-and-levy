"""Common anatomical parts. Nothing in this module knows an occupation, team or loadout."""
from .patterns import *

def grip_hand(sign,covered=False):
    b=Batch()
    # Work gloves have a low cuff and folded fingers around a 32 mm round handle.
    shell(b,[(-.375,.022,.038),(-.35,.045,.053),(-.312,.042,.048),(-.284,.036,.041),
             (-.259,.044,.046),(-.241,.047,.053)],apron_dark if covered else sun_skin,28,10,caps=True)
    if covered:seam(b,lambda a,t:(.047*sin(a),-.052*cos(a),-.244+.007*cos(a*2)),0,.004,leather)
    for j in range(4):
        y=-.034+.022*j
        b.sweep([(sign*.029,y,-.309),(sign*.044,y,-.331),(sign*.044,y,-.361),(sign*.018,y,-.38),
            (-sign*.013,y,-.371),(-sign*.024,y,-.355)], [.009,.012,.012,.011,.011,.007],brown if covered else sun_skin,9)
    b.sweep([(-sign*.027,.027,-.305),(-sign*.041,.008,-.331),(-sign*.039,-.035,-.354),(0,-.044,-.359)],
            [.014,.018,.016,.011],brown if covered else sun_skin,10)
    return b


def heads():
    face,eyes=human.build_head()
    details=grooming.beards(face)
    crop=grooming.haircut('hair-cropped')
    pinned=grooming.haircut('hair-knot')
    human.simplify(face,31200)
    def frame(v):
        return (v-Vector((0,0,1.655)))*1.013
    def pigment(p,c):
        value=human.complexion(p,None)[1]
        return lip if value<.79 else skin_warm if value<.95 else skin
    for female,key in ((False,'m-'),(True,'f-')):
        def fit(obj):
            if not female:return obj
            other=human.copy_of(obj,obj.name+'-female')
            form.fit(other,True)
            return other
        b=Batch()
        bind(b,fit(face),frame,pigment)
        bind(b,fit(eyes),frame,lambda p,c:sclera if c[0]>.28 else eye if c[0]>.03 else shadow)
        bind(b,fit(details['brows']),frame,dark_hair)
        yield key+'head',b
    # Both bodies can wear either cut. A fitted crown hides only the hair
    # actually covered by a hat. The face never changes on removing it.
    for style,cut in (('crop',crop),('knot',pinned)):
        for covered in (False,True):
            b=Batch()
            bind(b,cut,frame,lambda p,c:hair if c[0]>.66 else locks,
                 (lambda p:p.z<1.727) if covered else None)
            yield style+('-under' if covered else ''),b
    for length in ('short','full'):
        b=Batch()
        bind(b,details['beard-'+length],frame,lambda p,c:hair if c[0]>.59 else locks)
        yield 'beard-'+length,b

def anatomy(arm,female):
    neck=Batch()
    shell(neck,[(.397,.131,.114,.006),(.455,.117,.096,.008),(.501,.08,.079,.016),
           (.53,.062,.064,.007),(.605,.06,.061,.005)],skin_warm,40,16)
    yield 'neck',fit_body_layer(neck,female,(0,0,.95))
    def upper(p):
        q=local(p,ARM_JOINT,ELBOW-ARM_JOINT)
        return Vector((q.x*1.05,q.y*1.05,q.z*1.212))
    b=Batch()
    bind(b,arm,upper,sun_skin,lambda p:p.x>.19 and .06<period.along_arm(p)<.307)
    b.blob((0,0,-.326),(.052,.055,.058),sun_skin,0,3,smooth=True)
    yield 'upper-arm',radial(b,.85 if female else 1.)
    def fore(p):
        q=local(p,ELBOW,WRIST-ELBOW)
        return Vector((q.x*1.066,q.y*1.057,q.z*1.135))
    b=Batch()
    bind(b,arm,fore,sun_skin,lambda p:p.x>.25 and -.28<fore(p).z<.019)
    b.blob((0,0,-.012),(.049,.055,.062),sun_skin,0,3,smooth=True)
    yield 'forearm',radial(b,.88 if female else 1.)

def make(workshop):
    before=set(bpy.data.objects)
    parts=list(heads())
    arm=form.solid('Arm',form.arm(),(.077,-.135,.956),(.61,.16,1.558),.006,mirror=False)
    for key,female in (('m-',False),('f-',True)):
        parts.extend((key+name,part) for name,part in anatomy(arm,female))
    parts.extend([('hand-l',grip_hand(1)),('hand-r',grip_hand(-1))])
    discard_sources(before)
    workshop.section('Anatomy and grooming')
    for key,b in parts:workshop.add(key,b)

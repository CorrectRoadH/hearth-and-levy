"""Common anatomical parts. Nothing in this module knows an occupation, team or loadout."""
from .patterns import *

def grip_hand(sign,covered=False,relaxed=False):
    """Fingers close around the grip centre at 340 mm, thumb on the leading side."""
    b=Batch()
    hide=brown if covered else sun_skin
    palm=apron_dark if covered else sun_skin
    cuff=.044 if covered else .035
    shell(b,[(-.352,.009,.031,0,sign*.024),(-.34,.017,.045,0,sign*.024),
             (-.316,.024,.046,0,sign*.015),(-.294,.032,.039,0,sign*.005),
             (-.27,cuff,.037,0,0),(-.25,cuff,.038,0,0),(-.231,.03,.031,0,0)],
          palm,32,16,caps=True)
    if covered:
        b.lathe((0,0,0),[(-.28,.042,.041),(-.272,.046,.046),(-.241,.048,.049),
            (-.237,.046,.046)],apron_dark,32,smooth=True)
        for z in (-.273,-.243):b.hoop((0,0,z),.046,.002,brown)
    for j,length in enumerate((.074,.081,.077,.063)):
        y=-.033+.022*j
        r=(.0116 if covered else .0106)*(1-.14*(j==3))
        if relaxed:
            pts=[(.022,-.316),(.025,-.338),(.023,-.339-length*.32),
                 (.017,-.339-length*.62),(.006,-.338-length*.84),(-.006,-.338-length*.96),
                 (-.01,-.338-length*.97)]
        else:
            pts=[(.023,-.314),(.032,-.333),(.029,-.353),(.015,-.367),
                 (-.005,-.37),(-.022,-.359),(-.026,-.347)]
        b.sweep([(sign*x,y,z) for x,z in pts],[r*k for k in (1.18,1.1,1,.97,.93,.83,.41)],hide,12)
        b.blob((sign*.028,y,-.332),(.012,r,.014),hide,0,2,smooth=True)
    b.blob((-sign*.014,-.019,-.302),(.023,.022,.031),hide,0,2,smooth=True)
    thumb=[(-.019,-.023,-.294),(-.034,-.034,-.316),(-.038,-.033,-.333)]
    thumb+=([(-.035,-.035,-.345),(-.029,-.034,-.351)] if relaxed else
            [(-.038,-.016,-.352),(-.035,-.003,-.356)])
    b.sweep([(sign*x,y,z) for x,y,z in thumb],[.018,.016,.014,.012,.007],hide,14)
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
    parts.extend([('hand-l',grip_hand(1)),('hand-r',grip_hand(-1)),
                  ('rest-l',grip_hand(1,False,True)),('rest-r',grip_hand(-1,False,True))])
    discard_sources(before)
    workshop.section('Anatomy and grooming')
    for key,b in parts:workshop.add(key,b)

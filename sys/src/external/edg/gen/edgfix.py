#!/usr/bin/env python3
"""edgfix.py target.c float_pt.c -- in new output of cpfe, what APExp corrected
by hand in the old one. The reasons are in ../kencc_targ.h and in the 64-bit
text of the two files."""
import re,sys
def fun(s,name):
    i=s.index('static void _ZN29_INTERNAL_8_target_c_946d5afe3edg%sEv(void)\n'%name); i=s.index('{',i)
    return i,s.index('\n}',i)
def one(s,a,b):
    s,n=re.subn(a,b,s); assert n==1,(a,n); return s
p=sys.argv[1]; s=open(p,errors='surrogateescape').read()
i,j=fun(s,'23set_target_config_win64'); t=s[i:j]
t=one(t,r'(targ_jmp_buf_num_elementsE = )\d+U',r'\g<1>20U')
t=one(t,r'(targ_wchar_t_int_kindE = )\w+',r'\1_ZN3edg15ik_unsigned_intE')
for v in ('27targ_double_field_alignment','32targ_long_double_field_alignment'):
    t=one(t,r'(_ZN3edg%sE = \(\(_ZN3edg16a_targ_alignmentE\))4U\)'%v,r'\g<1>8U)')
s=s[:i]+t+s[j:]
i,j=fun(s,'24dump_target_config_win64'); t=s[i:j]
for v in ('TARG_DOUBLE_FIELD_ALIGNMENT_win64','TARG_LONG_DOUBLE_FIELD_ALIGNMENT_win64'):
    t=one(t,r'(%s"\)\), \(\(const char \*\)\(")4"'%v,r'\g<1>8"')
s=s[:i]+t+s[j:]
for v,b in (('25instantiate_extern_inline',1),('28instantiate_inline_variables',1),('31use_empty_struct_in_generated_c',0)):
    s=one(s,r'(\n_ZN3edg%sE = \(\(_ZN3edg9a_booleanE\))\d\)'%v,r'\g<1>%d)'%b)
open(p,'w',errors='surrogateescape').write(s)
p=sys.argv[2]; L=open(p,errors='surrogateescape').read().split('\n'); n=0
for k,l in enumerate(L):
    if ('host_fp_flt_max)' in l or 'host_fp_dbl_max)' in l) and '_ZN3edg16read_long_doubleEPhPKci(' in l:
        L[k]=l.replace('_ZN3edg16read_long_doubleEPhPKci(','_ZN3edg11read_doubleEPhPKci('); n+=1
assert n==2,n
open(p,'w',errors='surrogateescape').write('\n'.join(L))

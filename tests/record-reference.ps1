# Called by tests/reference.ps1 on an isolated Windows comparison host.
# Keep fixture and scratch directories separate. A probe starting a child
# must stage it and block both firewall paths in its own reference script.
param([Parameter(Mandatory)][ValidateSet('x86_64','aarch64')][string]$Guest,
      [Parameter(Mandatory)][string]$Locale, [switch]$DisposableClipboard, [switch]$DisposableRegistry,
      [switch]$Auxiliary)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/workspace.ps1"
. "$PSScriptRoot/growth.ps1"
$inchikiPriorTemp = Enter-InchikiWorkspace
try {
$architecture = [Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
$expected = if ($Guest -eq 'x86_64') { 'X64' } else { 'Arm64' }
if (!$IsWindows -or $architecture -ne $expected -or $Locale -ne (Get-Culture).Name) {
    throw 'record environment mismatch'
}
$serverSystem = (Get-CimInstance Win32_OperatingSystem).ProductType -ne 1
# On this specific auxiliary image, identical PEs returned both complete
# NTFS rename traces. Never extend this observation to the target build.
$serverScan = $false
if ($Auxiliary -and $serverSystem -and $Guest -eq 'x86_64' -and $Locale -eq 'en-US') {
    $release = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'
    $serverScan = "$($release.CurrentBuildNumber).$($release.UBR)" -eq '26100.34034'
}
$armRename = $false
if ($Auxiliary -and !$serverSystem -and $Guest -eq 'aarch64' -and $Locale -eq 'en-US') {
    $release = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'
    $armRename = $release.DisplayVersion -eq '25H2' -and
        "$($release.CurrentBuildNumber).$($release.UBR)" -eq '26200.10251'
}
# Synchronous file probes use a private working directory, including those
# that read the same file across launches.
$fileProbes = @(
    'ntfile','ntviews','infoheld','ntscan','scanmask','scanlayout','scanbounds','scanwin',
    'dirhandle','ntrelative','ntpath','ntremove','ntrename','renameroot','renameleaf','renamevalid',
    'renamewin','scanex','scanstep','scanreset','ntaccess','inforights','handleinfo','infobounds',
    'infowrite','infomove','infodelete','fsspace','fswire','fsbounds','fsnames',
    'fsansi','fsroots','fspaths','finalpath','finalmodes','fsmount','fsdevice','fschar','fstail','handlelife'
)
$nlsProbes = @('pageinfo','dbcs','charstep','mbedge','wcedge','fallback','pageorder','widewalk','sjisstrict','utfchars','defchars','nlsflags')
$localeProbes = @('localeid','lcnames','lcwire','lctext','lcnumber','lcformat','lcansi','lcwidth','lckana','lcvoice','lccase','lcbounds','lcbytes','ordinals','ordfind','pagememory','lcside','lctype','lcneutral','lccomb','lcflags','nlsload','lctag')
$classProbes = @('classes','classinfo','classsize','classbytes','classargs','classresize','classexchange','wndextra','subclass','wincreate','classnames')
$childProbes = @('childtree','childlife','childtext','childrect','childorder','childenum','childqueue','childlocate','childprop','childabort','childmake')
$viewProbes = @('childlinks','childfocus','childblur','childcapture','childshow','childmove','childdirty','childpaint','childclip','childdraw','childsync')
$areaProbes = @('areadirty','areapaint','areaclip','areadraw','areasync','areatwin','areamove','arearange','areapiece')
$bnProbes = @('btnclass','btntypes','btncheck','btnstate','btnclick','btnfocus','btnnotify','btnkey','btnmouse','btnstyle','btnsub','btnradio','btnrange','btntab','btnnext','dlgcheck','dlgnumber','dlgparse')
$stProbes = @('btnmeta','btnkeyx','btncancel','btnspace','btnreenter','btnhit','dlgdigits','dlgspace','dlgextent','dlgroute','statictext','staticmsg','statichit','staticrect','staticnotify')
$edProbes = @('editmeta','editstyle','editbase','editsels','editlines','editcopy','editbounds','editlimit','editnotify','editorder','editstate','editundo','editmerge','editreplace','editreadonly','editpass','editfilter','editkeys','editwide','editfocus','ctrlstyle')
$clipFormats = @('clipdict','clipmeta','cliptext','clipblob','clipupdate','cliplisten','cliprepeat','clipmix','clipnotice','clipcount','cliplate')
$clipEdits = @('editclip','editcut','editpaste','editpastekey','editsecret','editclimit','editclog','editcread','editclock')
$epProbes = @('editmargin','editarea','editwhere','editword','editmotion','editquery','editreturn','editsaturate')
if ($DisposableClipboard) { $epProbes += $clipEdits }
$lbProbes = @('lbmeta','lbstyle','lbbase','lbdata','lbinsert','lbdelete','lbempty','lbclear','lbfind','lbtext','lbsort','lbview','lbrect','lbpoint','lbheight','lbscroll','lbsel','lbmultiple','lbrange','lbextended','lbanchor','lbkeys','lbchars','lbfocus','lbnotify','lbmouse','lbreenter','lbnone')
$lxProbes = @('lbcursor','lbpos','lbdelpos','lbkeyboard','lbmultikey','lbextkey','lbmulticlick','lbextclick','lbcancel','lbspace','lbwheel','lbvertical','lbcharplain','lbquery','lballoc','lbstep','lbout','lbedges','lbtrack','lbroute')
$lyProbes = @('lbcompare','lbcache','lbreserve','lbgrowth','lberrors','lbtexterr','lbrecterr','lbexplicit')
$cbProbes = @('cbmeta','cbstyle','cbbase','cbtext','cblabel','cbdata','cbselect','cbinsert','cbdelete','cbclear','cbsearch','cbsort','cberrors','cbsize','cbview','cbstorage','cbheight','cbextended','cbkeys','cbchars','cbfocus','cbnotify','cbshow','cbnav','cbreturn','cbescape','cbwheel','cbreenter','cbmouse','cbwidth')
$gdProbes = @('iconmono','iconcolor','iconplanes','iconcoverage','icontransfer','gdiscale','gdiorigin','gdilarge','gdisqueeze','gdifold','gdimirror','gdicrop','gdiinplace','gdirop','gdihalf','gdizero','gditrans','gditmask','gditrans24','gdialpha','gdipixel','gdifade','gdiarea','gdiblend24','gdibadblend','gdiacolor','gdigrad','gditriangle','gdigclip')
$ghProbes = @('gdihaxis','gdihwider','gdihnarrow','gdihlevels','gdihup','gdihdown','gdihmid','gdihthin','gdihred','gdihbasis','gdihcross','gdihone','gdihsmall','gdihplain','gdihexact','gdihstep','gdih24','gdihshift','gdihflip','gdihedge')
$gyProbes = @('ghcolumn','ghrow','ghlevel','ghpair','ghfaint','ghsingle','ghtwice','ghcombo','ghwide','ghmixed','ghmirror','ghscale','ghline','ghpale','ghslope','ghsolid','ghblank','ghfull','ghsplit','ghpartial')
$gzProbes = @('gha23','gha34','gha56','gha68','gha78','gha810','gha710','gha47','gha49','gha36','gha69','gha58','ghshiftx','ghshifty','ghwhite','ghleft','ghtop','ghright','ghcorner','ghaxis')
$gnProbes = @('ghb412','ghb411','ghb410','ghb37','ghb59','ghb89','ghb79','ghb46','ghb38','ghb413','ghbend','ghbhalf','ghbsource','ghbbox','ghbsame','ghbmain','ghbanti','ghblow','ghbboard','ghbvalue')
$gtProbes = @('ghc313','ghc416','ghc517','ghc518','ghcnear','ghcabove','ghcfar','ghcside','ghcring','ghcother','ghcblue','ghcgreen','ghcedge','ghcleft','ghcupper','ghclower')
$apProbes = @('apcqueue','apcwait','apcmany','apcsignal','apcnested','apcthread','apcwake','apcdrop','apcnt','apclive','apcexit','apcrepeat','timerdispatch','poolwork','pooltimer','poolwait','poolcancel','regwait','timerqueue','timercadence')
$exProbes = @('exwrite','exevent','expair','exchain','exthreads','exresult','exsync','excursor','exerrors','exlarge','exdup','exnotify')
$ioProbes = @('ioalign','iostate','ioevent','iohandle','ioapc','ioalert','ioeof','iontoff','iomode','iocreate','ioreopen','iopair','ioend','iosend','iopoll','iobad','iosync','iozero')
$qcProbes = @('qcpost','qcempty','qcbatch','qccycle','qcalert','qcthread','qcsecond','qccopy','qcevent','qcfile','qcrebind','qcsync','qccall','qceof','qcmode','qcnosig','qcdenied','qclarge','qcpair')
$aqProbes = @('aqopen','aqearly','aqread','aqready','aqboth','aqmsg','aqsplit','aqcancel','aqall','aqglobal','aqthread','aqcancelopen','aqeof','aqtime','aqworker','aqex','aqdup','aqfile','aqport','aqportcancel','aqportopen','aqreconnect')
$qdProbes = @('qdzero','qdwake','qdrelay','qdeofbatch','qdmanual','qdduplex')
$arProbes = @('arcancel','arorder','armsg','arpartial','arportevent','arportbit','arready','arskip','arskipwait','arportmsg','arportall','ardup','ardied','arreset','arlisten','arnosignal','ardefer')
$anProbes = @('anwait','ansend','anread','ancancel','analert','anmsg','ancontext','anport','annoctx','anerror','anpartial','anoffset','anlisten','anapcevent')
$axProbes = @('axall','axex','axreuse','axcancelapc','axexapc','axreadywarn','axportwarn','axnopacket','axntevent','axntcancel','axntmany','axntfull')
$mwProbes = @('mwempty','mwpost','mwread','mwcheck','mwflags','mwmasks','mwboth','mwmore','mwfilter','mwlegacy','mwget','mwinput','mwclass','mwquit','mwthread','mwwait','mwtimer','mwevents','mwsignal','mwwrong','mwall','mwalllate','mwrelease','mwtimeout','mwapc','mwapclate','mwbad','mwcount','mwpipe')
$myProbes = @('myquit','mydouble','myorder','myfilter','mythread','mymanual','myempty','myinvalid','mywait','myflags','mymask','myall','myboth','myavail','mypeek')
$fdProbes = @('fdadd','fddelete','fdmove','fdcase','fdfolder','fdfoldmove','fddeep','fddirect','fdleave','fdignore','fdmore','fdsmall','fdexact','fdcancel','fdagain','fdclose','fdport','fdportev','fdapc','fddup','fdtwo','fdattr','fdsize','fdwrite','fdhandle','fdnomask','fdalign','fdaccess','fdbad')
$mzProbes = @('mzquitonly','mzthreadonly','mzthreadget','mzquitget','mzthreadfilter','mzquitfilter','mzquitseen','mzquitall','mzlast','mzextras','mzold','mzprior','mzfailed','mzpriorboth','mzany','mzsingle','mzagain','mzbefore','mzmask','mzanyafter','mzallget','mzzero')
$feProbes = @('fecase','fereplace','febatch','feoverflow','fedirect','fechanged','fetree','femovechild','femoveroot','feclose','feabort','feapccancel','feapcport','fedual','fezero','feunaligned','feclosepending','fesync','fesyncshort','fesyncmove','fesyncdir')
$fnProbes = @('fnbasic','fnbuffer','fnmany','fndirs','fntree','fnmask','fnfile','fnattrs','fnsize','fnrename','fnhandle','fndup','fnbad','fnansi','fnclose','fnrenameparent','fnremoved')
$fxProbes = @('fxadd','fxclassic','fxfull','fxdos','fxlong','fxzero','fxclass','fxshort','fxexact','fxunder','fxdel','fxcreate','fxrmdir','fxmove','fxrename','fxdeep','fxcross','fxattrs','fxsize','fxdata','fxreplace','fxdirpair','fxapc','fxport','fxabort','fxremoved','fxdisarm','fxrepeat','fxmulti')
$rnProbes = @('rnvalue','rnrepeat','rnerase','rnfirst','rnname','rnchild','rntree','rndeeper','rnprefix','rnnone','rnbits','rnfilter','rnreadonly','rnright','rnclosed','rnclose','rnkeygone','rnshared','rntwo','rnchanged','rnlater','rnthread','rnagnostic','rnsync','rnsyncev','rninvalid','rnalias','rnaccess','rnnt')
$fyProbes = @('fyshort','fylow','fynumeric','fycaps','fynolow','fyspace','fymulti','fyupper','fydash','fyunder','fyplus','fydot','fyclass','fyrevert','fyfull','fynarrow','fysizes','fymedium','fylong','fylarge','fygone','fydel83','fymove83','fychange','fychange83','fyitem','fyfolder','fyredraw','fynested')
$hdProbes = @('hdwait','hdset','hdevent','hdzero','hdequal','hdclose','hdtransfer','hdparent','hdprotected','hdinvalid','hdsem','hdpost','hdsemall','hdmutex','hdown')
$gvProbes = @('gvword','gvquad','gvnone','gvblob0','gvblob1','gvblob3','gvblob4','gvblob5','gvblob7','gvblob8','gvblob9','gvsmall','gvmissing','gvnames','gvsubkey','gvaccess','gvflags','gvoutputs','gvempty','gvterminator','gvsingle','gvuntermed','gvnull','gvmulti','gvlist','gvtrunc','gvlistzero','gvonezero','gvstype','gvmtype','gvexpand','gvfilter','gvcapacity','gvexpanded','gvunknown','gvexpandend','gvexpandnul')
$fzProbes = @('fzwide1','fzwide2','fzwide3','fzwide4','fzwide5','fzwide6','fzwide7','fzwide8','fzwide9','fzwide10','fzwide11','fzwide12','fzwide13','fzwide15','fzwide16','fzwide19','fzwide24','fzwide31','fzwide42','fzwide51','fzascii','fzbase','fzext','fzupper','fzdotted','fzfmtlead','fzfmttilde','fzfmtpunct','fzfmtend','fzfmtcomma','fzfmtequals','fzfmtbracket','fzfmtsemi','fzfmtlong','fzfmtunicode','fzfmtplain','fzdeepalias','fzdeepchild','fzdeeplong','fzsend','fzarrive')
$gwProbes = @('gwoutputs','gwclear','gwdenied','gwmissing','gwwrong','gwmasks','gwsubkey','gwblob','gwsz','gwempty','gwterm','gwonly','gwnull','gwlist','gwsingle','gwfew','gwlistzero','gwonezero','gwlittle','gwdouble','gwfits','gwraw','gwgrow','gwabsent','gwexpandend','gwexpandnul','gwplain','gwexpandzero','gwshorten')
$rzProbes = @('rzshortone','rzshorttwo','rzshortthree','rzshortfour','rzshortmix','rzshorteight','rzshortnone','rzshorta','rzshortb','rzshortfull','rzshorteighta','rzshortcash','rzshorttilde','rzextra','rzplus','rzspace','rzdash','rzdotted','rzshort','rzjp','rzb','rzsmall','rzlarge','rzlong','rznotime','rzdot','rzdottwo','rzdota','rzlongext','rzcaps','rzlongbase','rzquestion','rzfour','rzjpfolder','rzmixed','rza1','rzzero','rzcaption','rzsam','rzquoted')
$gxProbes = @('gxterm','gxnext','gxnul','gxzero','gxone','gxstring','gxmulti','gxmlong','gxmzero','gxmmore','gxmfirst','gxexterm','gxexnext','gxexnul','gxbin','gxnone')
$ryProbes = @('ryresize','ryresizeagain','ryshrink','ryshrinkagain','ryback','rybackagain','ryadjust','ryadjustagain','ryshortresize','ryshortresizeagain','ryshortshrink','ryshortshrinkagain','ryshortback','ryshortbackagain','ryshortadjust','ryshortadjustagain','rylongresize','rylongresizeagain','rylongshrink','rylongshrinkagain','rylongback','rylongbackagain','rylongadjust','rylongadjustagain','ryrename609','ryrename629','ryrename645','ryrename701','ryoriginal609','ryoriginal629','ryoriginal645','ryoriginal701','ryextra609','ryextra629','ryextra645','ryextra701','rytwo','ryascii','ryspaces','ryext','ryblank','ryescape','rylongext','ryfirst','rymid','ryw','rydot','rybase')
$rsProbes = @('rsend','rsonce','rssame','rsgrow','rsreset','rstrunc','rszero','rssmaller','rsshortend','rsshortonce','rsshortsame','rsshortgrow','rsshortreset','rsshorttrunc','rsshortzero','rsshortsmaller','rswideend','rswideonce','rswidesame','rswidegrow','rslongend','rslongonce','rslongsame','rslonggrow','rslongreset','rslongtrunc','rslongzero','rslongsmaller')
$ruProbes = @('ruzero','rublank','rutiny','ruresident','ruonce','rupage','runext','rutwo','ruthird','rubyte','rusmall','rushrink','rualigned','ruextra','ruflush','rureopen','ruclose','rurepeat','ruextend','rureset','rucut','runew','ruappend','ruappendpage','ruappendlarge','ruskip','ruhole','ruholepage')
$rvProbes = @('rvbase','rvborder','rvlarge','rvresident','rvgrowth','rvshrink','rvtwo','rvlimit','rvpair','rvhold','rvsqueeze','rvntbase','rvntborder','rvntlarge','rvntresident','rvntgrowth','rvntshrink','rvnttwo','rvntlimit','rvntpair','rvnthold','rvntsqueeze')
$rwProbes = @('rwbase','rwsmall','rwbig','rwsteps','rwrandom','rwset','rwswap','rwpeer','rwshift','rwappend','rwsecond','rwoffset','rwjump','rwlength','rwhold','rwshrink','rwvacate','rwlong','rwkeep','rwnext','rwequal','rwthin','rwmiddle','rwlast')
$wpProbes = @('wpbase','wpinfo','wpchild','wpdetail','wpdescend','wpdeep','wphidden','wpdisabled','wpinvalid','wpbadinfo','wpbounds','wpsizes','wpodd','wpmore','wpparent','wprelative','wpset','wprestore','wpshow','wpvisible','wpflags','wpminpos','wpignored','wpwrong')
$wqProbes = @('wqbase','wqnormal','wqinactive','wqmini','wqsmall','wqminactive','wqminno','wqminhidden','wqrepeat','wqrestore','wqclose','wqopen','wqopenagain','wqhide','wqforce','wqdefault','wqmax','wqmaxmini','wqmaxhide','wqshowlog','wqhidlog','wqminlog','wqrestlog','wqresizelog','wqmaxlog','wqiconlog','wqopenlog','wqcloselog')
$wrProbes = @('wrbase','wrinactive','wractive','wrdeactivate','wrmin','wrminactive','wricon','wropen','wrclose','wrcloseactive','wrhide','wrhideclose','wrforce','wrforceactive','wrrestore','wrmax','wrmaxmin','wrmaxinactive','wrmaxhide','wrrepeat','wrnormal','wrpshow','wrpmin','wrpicon','wrpmax','wrpback','wrpflag','wrphide','wrpzoom','wrpopen','wrpchild','wrmaxinfo','wrmaxcustom','wrmaxold','wrmetric')
$wmProbes = @('wmarea','wmenum','wmclip','wmstop','wmpoint0','wmpoint1','wmpoint2','wmpoint3','wmbounds0','wmbounds1','wmbounds2','wmbounds3','wmview0','wmview1','wmview2','wmview3','wmbase','wmwrong','wmwide','wmansi','wmshort','wmother','wmzero','wmlarge','wmcross','wmnarrow')
$dzProbes = @('dzbase','dzmetricplain','dzmetric0','dzmetric48','dzmetric72','dzmetric96','dzmetric110','dzmetric120','dzmetric144','dzmetric168','dzmetric192','dzmetric240','dzmetric288','dzmetric384','dzrect0dplain','dzrect0dlegacy','dzrect1dlegacy','dzrect2dlegacy','dzrect3dlegacy','dzrect0d0','dzrect1d0','dzrect2d0','dzrect3d0','dzrect0d96','dzrect1d96','dzrect2d96','dzrect3d96','dzrect0d120','dzrect1d120','dzrect2d120','dzrect3d120','dzrect0d144','dzrect1d144','dzrect2d144','dzrect3d144','dzrect0d192','dzrect1d192','dzrect2d192','dzrect3d192')
$wyProbes = @('wybase','wyzero','wyzoom','wycycle','wyrepeat','wykeep','wyfrommin','wyfrommax','wylow','wyactive','wyhidden','wyskip','wyclose','wycancel')
$ncProbes = @('ncbase','ncover','ncresizable','ncfixed','nctitle','ncborder','ncbox','nccontrol','ncvisible','ncpopup','ncbar','ncthick','nccaption','ncpopmenu','ncpopthick','ncdialog','ncnormaltool','ncedged','ncraised','ncsheet','ncstat','ncsmalltitle','ncmax','ncicon','ncstart','nchitmain','nchitmax','ncmsgmain1','ncmsgmain2','ncmsgmain3','nchittitle','ncmsgtitle1','ncmsgtitle2','ncmsgtitle3','nchitfixed','ncmsgfixed1','ncmsgfixed2','ncmsgfixed3','nchitraw','ncmsgraw1','ncmsgraw2','ncmsgraw3','nchittool','ncmsgtool1','ncmsgtool2','ncmsgtool3','ncmovemain','nctinymain','ncmovetitle','nctinytitle','ncmovepop','nctinypop')
$dmProbes = @('dmbase','dmstep58','dmstep68','dmstep78','dmstep88','dmstep98','dmstep108','dmstep118','dmstep128','dmstep138','dmstep148','dmstep158','dmstep168','dmstep178','dmstep188','dmstep198','dmstep208','dmstep218','dmstep228','dmstep238','dmstep248','dmstep258','dmstep268','dmstep278','dmstep288','dmstep298','dmstep308','dmstep318','dmstep328','dmstep338','dmstep348','dmstep358','dmstep368','dmstep378','dmfirst0','dmfirst4','dmfirst28','dmfirst30','dmfirst31','dmfirst71','dmedge96','dmedge110','dmedge144')
$syProbes = @('sybase','sycaption','syfixed','sypopup','sytool','symenu','symini','symaxi','syinitbase','syinitfixed','syinittool','syinitmenu','syinitmini','syinitmaxi','syshow00','syshow01','syshow30','syshow31','syshow70','syshow71','sylife0','sylife1','sychangeclose','sydelclose','syremoveclose','sychangemove','sydelmove','sychangemin','sydelmin','sychangepos','sydelpos','sychangesep','sydelsep','syremovesep','sychangeout','sydelout','sydefclose','sydefmove','sydefnone','sydefpos','sydefsep','sydefout','syinfo080','syinfo072','syinfo076','syinfo180','syinfo172','syinfo176')
$nxProbes = @('nxbase','nxover1','nxover2','nxover3','nxover4','nxlimitover0','nxlimitover1','nxlimitover2','nxlimitover3','nxlimitover4','nxlimitover7','nxlimitover9','nxmax0','nxmax1','nxmax2','nxmax3','nxmax4','nxfixed0','nxfixed1','nxfixed2','nxfixed3','nxfixed4','nxlimitfixed0','nxlimitfixed3','nxlimitfixed4','nxtool0','nxtool1','nxtool2','nxtool3','nxtool4','nxlimittool0','nxlimittool3','nxlimittool4','nxpanel0','nxpanel2','nxlimitpanel0','nxlimitpanel3','nxlimitpanel4','nxborder0','nxborder2','nxedge0','nxedge2','nxlimitedge0','nxmini0','nxmini1','nxlimitmini0','nxmaxi0','nxmaxi1','nxthick0','nxthick2','nxlimitthick0','nxnocap0','nxnocap1')
$msProbes = @('msbase','mspopup','msflag0','msflag1','msflag2','msflag3','msflag4','msflag5','msflag6','msstr0','msstr1','msstr2','msstr3','msget0','msget1','msget2','msget3','msget4','msget5','msget6','msget7','msins0','msins1','msins2','msins3','msins4','msmod0','msmod1','msmod2','msmod3','msmod4','mschk0','mschk1','mschk2','mschk3','mschk4','mschk5','mstree0','mstree1','mstree2','mstree3','mstree4','msitem0','msitem1','msitem2','msitem3','msitem4','msitem5','msitem6','msitem7','msinfo0','msinfo1','msinfo2','msinfo3','msbar0','msbar1','msbar2','msbar3')
$nyProbes = @('nybase','nyleft','nydown','nywide','nyhigh','nyshort','nytiny','nyodd','nylower','nybare','nytool','nyedge','nydialog','nyraised')
$mrProbes = @('mrbase','mrload1','mrload2','mrload3','mrload4','mrload5','mrload6','mrload7','mrload8','mrload9','mrload10','mrload11','mrsub0','mrsub7','mrsub9','mrdeep','mrrepeat0','mrrepeat7','mrrepeat9','mrclass0','mrclass1','mrclass2','mrclass3','mrkeys0','mrkeys1','mrkeys2','mrkeys3','mrkeys4','mrkeys5','mrkeys6','mrkeys7','mrkeys8','mrkeys9','mrcount0','mrcount1','mrcount3','mrsendopen','mrsendsave','mrsendassigned','mrsenddisabled','mrsendicon','mrsendheld','mrsendchange','mrsendlast','mrsendnested','mrsendprint','mrsendrelease','mrsendother','mrsendmore','mrsendletter','mrsendletteralt','mrsendlatin','mrsendnull','mrsendheldplain','mrsendascii','mrsendupper','mrsenddup','mrsendsys','mrsendsysdown','mrsendalt','mrsendchar','mrsendnamed','mrsendmissing','mrsendsmall')
$mbProbes = @('mbbase','mbitem1','mbitem2','mbitem3','mbmode1','mbmode2','mbmode3','mbmode4','mbmode5','mbsub','mbinfo0','mbinfo1','mbinfo2','mbinfo3','mbinfo4','mbinfosys','mbinfoobj','mbinfosize','mbmove11','mbmove10','mbmove81','mbmove80')
$mgProbes = @('mgbase','mghits10','mghits01','mghits30','mghits40','mghits32','mghits42','mghits02','mgrect00','mgrect10','mgrect01','mgrect30','mgrect40','mgrect32','mgrect42','mgrect02','mgpopup0','mgpopup1')
$tkProbes = @('tkbase','tkesc','tkstop','tkinit','tkenter','tkpick','tksend','tknest','tkdeep','tkgray','tkquiet','tksilent','tkcancel','tkkey','tkalign','tkmid')
$dgProbes = @('dgbase','dgbaseback','dgcancel','dgcancelback','dgedit','dgeditback','dgtoggle','dgtoggleback','dgradio','dgradioback','dgsecond','dgsecondback','dgcustom','dgcustomback','dgroot','dgrootback','dgokgo','dgokesc','dgcancelgo','dgcancelesc','dgtogglego','dgtoggleesc','dgradiogo','dgradioesc','dgeditgo','dgeditesc','dgrootgo','dgrootesc','dgradioleft','dgeditleft','dgradioup','dgeditup','dgradioright','dgeditright','dgradiodown','dgeditdown','dgprev','dgnext','dgnodflt','dgnonego','dgtell','dglockok','dglockcancel','dgskip','dgmisplaced','dgmisdirect','dgthread','dgansi','dgspace','dgtext','dgdrop','dgextra','dgarrow','dgtabchar','dgcr','dgquit','dgsmall','dgkana','dgkeyup','dgsys','dglabel','dgmark','dgapply','dgrad','dgunknown','dgapp','dgwantstab','dgwantsgo','dgwantsesc','dgwantsdown','dgwantsmessage','dgwantsdestroy','dgfall','dgalt','dgmatch','dgself','dgother')
$geProbes = @('gebase','gebottom','geleft','geright','geempty','genull','gezero','geframe')
$diProbes = @('dibase','dibaseex','dibasemem','dibasenone','dibasezero','disize','disizeex','disizemem','disizenone','disizezero','didefault','dinext','diselect','diback','diok','dicancel','ditab','difocus','diother','diinit','diinitex','diinitmem','diinitnone','diinitzero','dipost','dipostex','dipostmem','dipostnone','dipostzero','dienter','diesc','diplain','diplainex','diplainmem','diplainnone','diplainzero')
$dtProbes = @('dtbase','dtrepeat','dtthread','dtmessage','dtseveral','dtrerequest','dtpost','dtbefore','dtseries','dtidle','dtpopup','dtpopmore','dtpopthread','dtpopmsg','dtpopagain','dtpopkey','dtpopidle')
$bxProbes = @('bxinspect','bxbase','bxclickok','bxok','bxcancel','bxenter','bxabort','bxretry','bxignore','bxyes','bxno','bxstop','bxsave','bxdecline','bxfail','bxattempt','bxcontinue','bxclose','bxcloseok','bxlocked','bxescape','bxtab','bxarrow','bxinfo','bxquestion','bxwarning','bxerror','bxansi','bxexansi','bxmemory')
$awProbes = @('awbase','awbasecut','awbaseone','awbasezero','awbaseset','awbasesend','awbaseread','awctrl','awctrlcut','awctrlone','awctrlzero','awctrlset','awctrlsend','awctrlread','awedit','aweditcut','aweditone','aweditzero','aweditset','aweditsend','aweditread','aweditclass','aweditreal','awbtn','awbtncut','awbtnone','awbtnzero','awbtnset','awbtnsend','awbtnread','awbtnclass','awbtnreal','awlabel','awlabelcut','awlabelone','awlabelzero','awlabelset','awlabelsend','awlabelread','awlabelclass','awlabelreal','awitem','awitemset','awitemnone','awitemabsent','awmessage','awmessageset','awmessagenone','awmessageabsent','awclassone','awclasszero','awempty','awnull')
$txProbes = @('txbase','txline','txsingle','txnarrow','txexplicit','txcr','txlf','txcrlf','txtail','txempty','txzero','txnone','txblank','txmulti','txprefix','txdouble','txend','txhide','txunder','txliteral','txwrap','txwords','txkeep','txsinglewrap','txmargin','txcenter','txbottom','txtabs','txtabsize','txstop','txunclip','txedit','txleft','txmiddle','txright','txclear','txclip','txclipr','txclipfree','txwide')
$teProbes = @('txedges')
$caProbes = @('cabase','caext','caatom','cawide','cawideatom','caunicode','cafromatom','canative','canull','caempty','caaaall','caaashort','caaaone','caaazero','caaawrite','caaasend','caaasendw','caawall','caawshort','caawone','caawzero','caawwrite','caawsend','caawsendw','cawaall','cawashort','cawaone','cawazero','cawawrite','cawasend','cawasendw','cainfo','cainfoex','cainfoatom','cainfow','caslots')
$csProbes = @('cswindowaa','cswindowaw','cswindowwa','cswindowww','csshortaa','csshortaw','csshortwa','csshortww','csclassaa','csclassaw','csclasswa','csclassww','csfetchaa','csfetchaw','csfetchwa','csfetchww','csgetclsaa','csgetclsaw','csgetclswa','csgetclsww')
$cqProbes = @('cqbase','cqaqwaa','cqaqawa','cqaqwwa','cqaqaaw','cqaqwaw','cqaqaww','cqaqwww','cqataaa','cqatwaa','cqatawa','cqatwwa','cqwqaaa','cqwqwaa','cqwqawa','cqwqwwa','cqwqaaw','cqwqwaw','cqwqaww','cqwqwww','cqwtaaa','cqwtwaa','cqwtawa','cqwtwwa')
$ctProbes = @('ctabase','ctaagetter','ctawsetter','ctawgetter','ctwasetter','ctwagetter','ctwwsetter','ctwwgetter')
$rkProbes = @('rkjzeroa','rkjzerob','rkjtinya','rkjtinyb','rkjbasea','rkjbaseb','rkjneara','rkjnearb','rkjstarta','rkjstartb','rkjleada','rkjleadb','rkjhigha','rkjhighb','rkjedgea','rkjedgeb','rkjplusa','rkjplusb','rkjoutera','rkjouterb','rkjpasta','rkjpastb','rkjfara','rkjfarb','rkdzeroa','rkdzerob','rkdtinya','rkdtinyb','rkdbasea','rkdbaseb','rkdneara','rkdnearb','rkdstarta','rkdstartb','rkdleada','rkdleadb','rkdhigha','rkdhighb','rkdedgea','rkdedgeb','rkdplusa','rkdplusb','rkdoutera','rkdouterb','rkdpasta','rkdpastb','rkdfara','rkdfarb')
$qtProbes = @('qtbase','qtasynthpeek','qtapostget','qtapostpeek','qtwsynthget','qtwsynthpeek','qtwpostget','qtwpostpeek')
$tzProbes = @('tzseason','tzdates','tzprofile','tzex')
$asProbes = @('ascore','asfiles','asload','asname')
$zxProbes = @('tzpacific','tzoptions')
$tempProbes = @('tempdir','tempnames','tempcreate','tempwide','temprange')
$showProbes = @('showcon','showgui')
$binaryProbes = @('binquery','startdetail')
$executeProbes = @('execwide','execansi','imgpipe','assocfind','assocwa','assocaw','imgorder','assocprobe','assocsmall','assocclip','assocnone','findcross','findfirst')
$imageProbes = @('imgpath','imgsizes','imgerrors','imgnative','imgcounts','imgchild')
$startupProbes = @('startinfo','startwide','startansi','tempempty')
$argumentProbes = @('argvfirst','argvquoted','argvslash','argvenv')
$layoutProbes = @('winnameedge','winfqdn','temppad','topoedge')
$shellProbes = @('taskmem','shellpath','shellbad','shelltree','shellset')
$topologyProbes = @('topocpu','topolegacy','toponuma')
$whoProbes = @('windirs','winprofile','winphysical')
# volnames selects the filesystem expectation for all later probes.
$wordProbes = @('volnames','cqjp','memstream','memseek','linkedit','longfile','findpaths','shltext','shljoin','shldirs','cchfile','cchroot','cchjoin','cchalloc','msilevel','msifeaturetext','msiattrbase','msiattrinfo','msipooltext','ucrtdll','ucrtheap','ucrttext','ucrtargs','ucrtenv','ucrtio','ucrtfile','ucrtseek','dlgname','ucrtexit','ucrtworker','crtlegacy','ownerbox','ownfocus','ownshown','classcolor','ucrtnum','msnum','ucrtfmt','msfmt','ucrtbad','ucrtcopy','mscopy','ucrtcase','mscase','ucrtclear','ucrtedge','msedge','ucrtorder','msorder','ucrtcmp','ucrtsize','mssize','ucrtdtor','ucrtdigit','msdigit','multiline','editbreak','editmove','editpage','editheight','editlf','editpoint','editmutate','editwatch','ucrtpivot','mspivot','ucrtfold','msfold','edittabs','editformat','editquota','editreflow','msiidentity','msiverlang','msiverify','msivolume','msireuse','msireplace','msiclear','msirules','msilookup','msifileparts','msicolumns','msiposition','vervolume','ucrtlex','mslex','ucrtcnt','mscnt','ucrtbytes','msbytes','ucrtlimits','mslimits','ucrtends','msends','ucrtshift','msshift','editcascade','editscope','editmarks','editoffset','editwrap','editmetrics','msichunks','bytelock','sharedlock','ntbyte','editsplits','editdelim','editinset','rangeevents','rangeasync','rangethread','rangezero','rangeport','rangent','rangepoint','rangeflags','rangeattach','rangedrain','rangeinitial','ntconflict','rangefast','ntcompletion','ntoffset','ntcursor','ntwarm','ntblocks','ntresult','nteofwin','ntcoldclose','ntzerofast','ntgrow','ntmode','ntduppos','editcontrol','editpunct','editchars','editwords','editdigit','editbracket','editundoformat','edithitthreshold','msienumex','msiexargs','msiindexes','msiabsent','msicodelen','udfault','normforms','normlimits','normerrors','normexports','normspace','normprefix','normorder','normretry','normscale','normreserved','normshort','normtail','normmixed','normastral','normreorder','normblock','normreplace','normstack','normshift','normtight','normspare','normchain','normspill','normlate','txsqueeze','txblankwrap','txtailwrap','txleadwrap','txpadwrap','txmaxwrap','ioeofstate') + $executeProbes + $showProbes + $binaryProbes + $imageProbes + $startupProbes + $layoutProbes + $argumentProbes + $shellProbes + $whoProbes + $tempProbes + $topologyProbes + $qtProbes + $cqProbes + $ctProbes + $rkProbes + $csProbes + $teProbes + $caProbes + $txProbes + @('awjp','txjp','cajp','ntattr') + $bxProbes + $awProbes + $fileProbes + $nlsProbes + $localeProbes + $classProbes + $childProbes + $viewProbes + $areaProbes + $bnProbes + $stProbes + $edProbes + $epProbes + $lbProbes + $lxProbes + @('lbcharcmd','tray','traysetup','deskpack','dispatch','stamp') + $lyProbes + $cbProbes + $gdProbes + $ghProbes + $gyProbes + $gzProbes + $gnProbes + $gtProbes + $apProbes + $exProbes + $ioProbes + $qcProbes + $aqProbes + $qdProbes + $arProbes + $anProbes + $axProbes + $mwProbes + $myProbes + $fdProbes + $mzProbes + $feProbes + $fnProbes + $fxProbes + $fyProbes + $hdProbes + $fzProbes + $rzProbes + $ryProbes + $rsProbes + $ruProbes + $rvProbes + $rwProbes + $wpProbes + $wqProbes + $wrProbes + $wmProbes + $dzProbes + $wyProbes + $ncProbes + $dmProbes + $syProbes + $nxProbes + $msProbes + $nyProbes + $mrProbes + $mbProbes + $mgProbes + $tkProbes + $dgProbes + $geProbes + $diProbes + $dtProbes + $tzProbes + $asProbes + $zxProbes
$registryProbes = $rnProbes + $gvProbes + $gwProbes + $gxProbes
if ($DisposableRegistry) { $wordProbes += $registryProbes }
if ($DisposableClipboard) { $wordProbes += $clipFormats }

function Confirm-RecordBlock {
    param([string]$Path, [string[]]$RuleNames)
    $active = @(Get-NetFirewallRule -PolicyStore ActiveStore -Name $RuleNames)
    if ($active.Count -ne 2) { throw 'missing record firewall rule' }
    foreach ($direction in 'Inbound','Outbound') {
        $rule = @($active | Where-Object Direction -eq $direction)
        if ($rule.Count -ne 1 -or $rule[0].Enabled -ne 'True' -or
            $rule[0].Profile -ne 'Any' -or $rule[0].Action -ne 'Block') {
            throw "$direction block missing"
        }
        $app = @($rule | Get-NetFirewallApplicationFilter)
        if ($app.Count -ne 1 -or [Environment]::ExpandEnvironmentVariables($app[0].Program) -ne $Path) {
            throw "$direction program path mismatch"
        }
    }
}

function Invoke-RecordProbe {
    param([string]$Opt, [string]$Path, [string]$Hash, [string]$Folder, [int]$Attempt = 1)
    $dir = [IO.Directory]::CreateTempSubdirectory('inchiki-folders-')
    try {
        $visits = if ($Opt -in $showProbes) { 8 } elseif ($Opt -eq 'infoheld') { 2 } else { 1 }
        foreach ($visit in 1..$visits) {
            $p = [Diagnostics.Process]::new()
            $memory = [IO.MemoryStream]::new()
            try {
                $p.StartInfo.FileName = $Path
                $p.StartInfo.WorkingDirectory = $dir.FullName
                $p.StartInfo.UseShellExecute = $false
                $p.StartInfo.RedirectStandardOutput = $true
                if ($Opt -eq 'ucrtio') { $p.StartInfo.RedirectStandardInput = $true }
                if ($Opt -eq 'ucrtargs') {
                    $p.StartInfo.Arguments = Get-Content -LiteralPath "$Folder/args.txt" -Encoding utf8
                }
                if ($Opt -in $showProbes) { $p.StartInfo.Arguments = [string]($visit - 1) }
                Confirm-RecordBlock -Path $Path -RuleNames $rules.Name
                if (!$p.Start()) { throw "$Opt start" }
                if ($Opt -eq 'ucrtio') {
                    $payload = [byte[]](74,0,26,13,10,65,67,120,13,10,113,13,89,10,90,49,50,26,75)
                    $p.StandardInput.BaseStream.Write($payload, 0, $payload.Length)
                    $p.StandardInput.Close()
                }
                if (!$p.WaitForExit(5000)) {
                    $p.Kill($true)
                    $p.WaitForExit()
                    throw "$Opt timeout"
                }
                $p.StandardOutput.BaseStream.CopyTo($memory)
                # On the disposable desktop another process can hold the
                # clipboard during empty() or the initial WM_COPY. Only
                # editclock uses step 23 exclusively before its first note.
                $clipboardBusy = (($Opt -in $clipEdits -or $Opt -in $clipFormats) -and $p.ExitCode -eq 20) -or
                                 ($Opt -eq 'editclock' -and $p.ExitCode -eq 23)
                if ($clipboardBusy -and $Attempt -lt 3 -and
                    !$memory.Length -and !$dir.GetFileSystemInfos().Count) {
                    Write-Warning "$Guest $Opt $Hash clipboard unavailable, attempt=$Attempt exit=$($p.ExitCode)"
                    Start-Sleep -Milliseconds (120 * $Attempt)
                    Invoke-RecordProbe -Opt $Opt -Path $Path -Hash $Hash -Folder $Folder -Attempt ($Attempt + 1)
                    return
                }
                # The original WM_CHARTOITEM probe required a callback
                # for a string-backed list. It fails its own precondition.
                if ($Opt -eq 'lbcharcmd') {
                    if ($p.ExitCode -ne 4 -or $memory.Length -or $dir.GetFileSystemInfos().Count) {
                        throw "$Opt unexpected result $($p.ExitCode)"
                    }
                    Write-Host "$Guest $Opt $Hash known invalid precondition exit=4"
                    continue
                }
                if ($Opt -eq 'infoheld') {
                    $value = [Text.Encoding]::ASCII.GetString($memory.ToArray())
                    if ($p.ExitCode -ne 0 -or $value -cne "$visit") { throw "infoheld visit=$visit step=$($p.ExitCode)" }
                    $stored = $dir.GetFiles()
                    if (($visit -eq 1 -and ($stored.Length -ne 1 -or $stored[0].Length -ne 24)) -or
                        ($visit -eq 2 -and $dir.GetFileSystemInfos().Count)) { throw 'infoheld stored data' }
                    Write-Host "$Guest infoheld $Hash visit=$visit exit=0"
                    continue
                }
                $count = if ($Opt -eq 'ntfile') { 80 } else { 96 }
                # Both MB_OK reference systems use control ID 2, not
                # IDOK. Keep the original guest's failed lookup as-is.
                if ($Opt -eq 'bxbase') {
                    if ($p.ExitCode -ne 50 -or $memory.Length -or $dir.GetFileSystemInfos().Count) {
                        throw "$Opt unexpected result $($p.ExitCode)"
                    }
                    Write-Host "$Guest $Opt $Hash no IDOK child, guest check exit=50"
                    continue
                }
                # Record all dialog precondition failures before failing
                # this group. Never accept an empty or partial record.
                if ($Opt -in $bxProbes -and $p.ExitCode -ne 0 -and !$memory.Length -and
                    !$dir.GetFileSystemInfos().Count) {
                    $boxFailures.Add("$Opt step $($p.ExitCode)")
                    Write-Warning "$Guest $Opt $Hash step $($p.ExitCode)"
                    continue
                }
                if ($Opt -in 'msifeaturetext','msiattrbase','msiattrinfo','msipooltext' -and $p.ExitCode -ne 0) {
                    # Preserve any partial trace and the exact failed operation.
                    # Leave the final job failure in place and collect independent probes.
                    $step = $p.ExitCode -band 255
                    $code = $p.ExitCode -shr 8
                    $operation = switch ($step) {
                        12 { 'CloseHandle' }
                        50 { 'MsiOpenDatabaseW' }
                        51 { 'MsiDatabaseOpenViewW' }
                        52 { 'MsiViewExecute' }
                        53 { 'MsiViewFetch' }
                        54 { 'MsiRecordGetStringW' }
                        55 { 'Release database handles' }
                        61 { 'MsiCloseHandle' }
                        59 { 'GetFullPathNameW' }
                        60 { 'MsiOpenPackageExW' }
                        default { 'probe' }
                    }
                    $failure = "$Opt $operation step=$step code=$code bytes=$($memory.Length)"
                    $recordFailures.Add($failure)
                    Write-Warning "$Guest $Hash $failure"
                    if ($memory.Length -eq 4*$count) {
                        $raw = $memory.ToArray()
                        $partial = (0..($count-1) | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join ' '
                        Write-Host "$Guest $Opt $Hash failed-trace=[$partial]"
                    }
                }
                if ($Opt -in 'msifeaturetext','msiattrbase','msiattrinfo','msipooltext') {
                    # Read-only database and package probes leave one private
                    # file even when a query fails. Verify it in that case too.
                    if ($p.ExitCode -ne 0 -and !$dir.GetFileSystemInfos().Count) { continue }
                    # Keep the input available for an independent check once
                    # every process-local package handle has been released.
                    $fixture = if ($Opt -eq 'msifeaturetext') { 'PrivateFeatureText.msi' } else { 'PrivateLabels.msi' }
                    $media = switch ($Opt) {
                        msifeaturetext { 'msipkg' }
                        msiattrbase { 'msiattrbase' }
                        msiattrinfo { 'msilabels' }
                        msipooltext { 'msipooltext' }
                    }
                    $files = $dir.GetFileSystemInfos()
                    if ($files.Length -ne 1 -or $files[0] -isnot [IO.FileInfo] -or
                        $files[0].Name -cne $fixture -or ($files[0].Attributes -band [IO.FileAttributes]::ReparsePoint)) {
                        throw "$Opt unexpected package directory"
                    }
                    $digest = (Get-FileHash -LiteralPath $files[0].FullName -Algorithm SHA256).Hash.ToLowerInvariant()
                    if ((Get-Content -LiteralPath "tests/$media/PACKAGES.sha256") -cnotcontains "$digest  $Guest/Files.msi") {
                        throw "$Opt changed package"
                    }
                    $files[0].Delete()
                    if ($dir.GetFileSystemInfos().Count) { throw "$Opt package cleanup" }
                    Write-Host "$Guest $Opt package=$digest unchanged and removed"
                    if ($p.ExitCode -ne 0) { continue }
                }
                $prefix = if ($Opt -eq 'ucrtio') { 57 } else { 0 }
                if ($p.ExitCode -ne 0 -or $memory.Length -ne $prefix + 4*$count) { throw "$Opt step $($p.ExitCode) bytes=$($memory.Length)" }
                $raw = $memory.ToArray()
                if ($prefix) {
                    $hex = [Convert]::ToHexString($raw,0,$prefix).ToLowerInvariant()
                    Write-Host "$Guest $Opt $Hash stdout=$hex"
                    if ($hex -cne (Get-Content "$Folder/output.hex")) { $recordFailures.Add("$Opt stdout") }
                    $raw = [byte[]]$raw[$prefix..($raw.Length - 1)]
                }
                $report = (0..($count-1) | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join ' '
                Write-Host "$Guest $Opt $Hash record=[$report]"
                if ($dir.GetFileSystemInfos().Count) { throw "$Opt fixture remaining" }
                if ($Opt -eq 'ucrtdll') {
                    # Availability, never the address or code behind an export.
                    $r = $report.Split(' ')
                    if ($r[0] -ne '201' -or $r[8] -ne '201' -or $r[95] -ne '28') {
                        throw 'Unexpected runtime export map'
                    }
                    # Same 201 names and API set mappings on the two
                    # auxiliary images. Keep target evidence separate.
                    if ((($serverSystem -and $Guest -eq 'x86_64') -or $armRename) -and
                        $report -cne (Get-Content "$Folder/observed.txt")) {
                        throw 'Reference runtime export list changed'
                    }
                    continue
                }
                $expectedCrt = 'expected.txt'
                if ($Guest -eq 'aarch64' -and $Opt -in 'ucrtcase','ucrtfold','msfold','ucrtlex','mslex','ucrtcnt','mscnt','ucrtbytes','msbytes','ucrtlimits','mslimits','ucrtends','msends','ucrtshift','msshift') {
                    $expectedCrt = 'expected-arm64.txt'
                }
                if ($Opt -in 'multiline','editbreak','editmove','editpage','editheight') {
                    $lengths = @{ multiline=91; editbreak=87; editmove=88; editpage=58; editheight=73 }
                    if ([int]$report.Split(' ')[95] -ne $lengths[$Opt]) {
                        throw "Incomplete $Opt multiline edit record"
                    }
                    if ((($serverSystem -and $Guest -eq 'x86_64') -or $armRename) -and
                        $report -cne (Get-Content "$Folder/expected.txt")) {
                        $recordFailures.Add($Opt)
                    }
                    continue
                }
                # The older editrange PE produced no complete record on either
                # reference image. Keep its Linux checks separate from editquota.
                if ($Opt -in 'editlf','editpoint','editmutate','editwatch','ucrtpivot','mspivot','ucrtfold','msfold','edittabs','editformat','editquota','editreflow','msiidentity','msiverlang','msiverify','msivolume','msireuse','msireplace','msiclear','msirules','msilookup','msifileparts','msicolumns','msiposition','vervolume','ucrtlex','mslex','ucrtcnt','mscnt','ucrtbytes','msbytes','ucrtlimits','mslimits','ucrtends','msends','ucrtshift','msshift','editcascade','editscope','editmarks','editoffset','editwrap','editmetrics','msichunks','bytelock','sharedlock','ntbyte','editsplits','editdelim','editinset','rangeevents','rangeasync','rangethread','rangezero','rangeport','rangent','rangepoint','rangeflags','rangeattach','rangedrain','rangeinitial','ntconflict','rangefast','ntcompletion','ntoffset','ntcursor','ntwarm','ntblocks','ntresult','nteofwin','ntcoldclose','ntzerofast','ntgrow','ntmode','ntduppos','editcontrol','editpunct','editchars','editwords','editdigit','editbracket','editundoformat','edithitthreshold','msienumex','msiexargs','msiindexes','msiabsent','msicodelen','udfault','normforms','normlimits','normerrors','normexports','normspace','normprefix','normorder','normretry','normscale','normreserved','normshort','normtail','normmixed','normastral','normreorder','normblock','normreplace','normstack','normshift','normtight','normspare','normchain','normspill','normlate','txsqueeze','txblankwrap','txtailwrap','txleadwrap','txpadwrap','txmaxwrap','ioeofstate','clipdict','clipmeta','cliptext','clipblob','clipupdate','cliplisten','cliprepeat','clipmix','clipnotice','clipcount','cliplate') {
                    $words = [int]$report.Split(' ')[95]
                    $sizes = @{ editlf=92; editpoint=87; editmutate=90; ucrtpivot=95; mspivot=95; ucrtfold=88; msfold=88; edittabs=60; editformat=65; editquota=89; editreflow=88; msiidentity=92; msiverlang=92; msiverify=72; msivolume=88; msireuse=46; msireplace=22; msiclear=87; msirules=95; msilookup=90; msifileparts=90; msicolumns=95; msiposition=80; vervolume=80; ucrtlex=90; mslex=90; ucrtcnt=90; mscnt=90; ucrtbytes=90; msbytes=90; ucrtlimits=90; mslimits=90; ucrtends=90; msends=90; ucrtshift=90; msshift=90; editcascade=56; editscope=76; editmarks=92; editoffset=82; editwrap=94; editmetrics=94; msichunks=30; bytelock=64; sharedlock=92; ntbyte=80; editsplits=94; editdelim=94; editinset=94; rangeevents=76; rangeasync=74; rangethread=25; rangezero=90; rangeport=65; rangent=72; rangepoint=88; rangeflags=84; rangeattach=87; rangedrain=88; rangeinitial=84; ntconflict=92; rangefast=92; ntcompletion=92; ntoffset=94; ntcursor=92; ntwarm=92; ntblocks=92; ntresult=94; nteofwin=94; ntcoldclose=92; ntzerofast=92; ntgrow=92; ntmode=92; ntduppos=92; editcontrol=94; editpunct=92; editchars=95; editwords=95; editdigit=94; editbracket=94; editundoformat=94; edithitthreshold=94; msienumex=92; msiexargs=88; msiindexes=88; msiabsent=84; msicodelen=90; udfault=56; normforms=88; normlimits=94; normerrors=90; normexports=89; normspace=93; normprefix=90; normorder=90; normretry=92; normscale=92; normreserved=90; normshort=90; normtail=90; normmixed=92; normastral=90; normreorder=90; normblock=90; normreplace=90; normstack=90; normshift=90; normtight=90; normspare=90; normchain=90; normspill=90; normlate=90; txsqueeze=90; txblankwrap=90; txtailwrap=90; txleadwrap=90; txpadwrap=90; txmaxwrap=90; ioeofstate=90; clipdict=88; clipmeta=90; cliptext=90; clipblob=80; clipupdate=90; cliplisten=56; cliprepeat=64; clipmix=91; clipnotice=90; clipcount=90; cliplate=88 }
                    # Windows 11 and the auxiliary Server disagree about completion of
                    # denied synchronous writes. Keep independent, full observations.
                    if ($Opt -in 'ntbyte','rangeinitial','ntconflict','ntoffset','ntblocks','ntresult') {
                        if ($serverSystem -and $Guest -eq 'x86_64' -and
                            $report -cne (Get-Content "$Folder/expected-server.txt")) {
                            $recordFailures.Add($Opt)
                        }
                        if ($armRename -and $report -cne (Get-Content "$Folder/expected.txt")) {
                            $recordFailures.Add($Opt)
                        }
                    }
                    if ((($serverSystem -and $Guest -eq 'x86_64') -or $armRename) -and
                        $Opt -in 'rangeattach','rangedrain','rangefast','ntcursor','ntwarm','nteofwin','ntcompletion',
                                  'ntcoldclose','ntzerofast','ntgrow','ntmode','ntduppos','msiabsent','msicodelen',
                                  'normastral','normreorder','normblock','normreplace','clipnotice','clipcount','cliplate',
                                  'normstack','normshift','normtight','normspare','normchain','normspill','normlate',
                                  'txsqueeze','txblankwrap','txtailwrap','txleadwrap','txpadwrap',
                                  'normreserved','normshort','normtail','normmixed',
                                  'clipdict','clipmeta','cliptext','clipblob','clipupdate','cliprepeat','clipmix','cliplisten',
                                  'udfault','normforms','normerrors','normlimits','normexports',
                                  'normspace','normprefix','normorder','normretry','normscale',
                                  'msiverlang','msiverify','msivolume','msireuse','msireplace','msiclear','msirules','msifileparts','msilookup','msiposition','msicolumns','msichunks','msienumex','msiexargs','msiindexes','editscope','editmarks','editoffset','editquota','editcascade','editmetrics','editinset','editsplits','editwords','editchars','editdigit','editbracket','editundoformat','edithitthreshold','editpunct','editcontrol','editreflow','editwrap','editdelim','bytelock','sharedlock','rangeevents','rangeasync','rangethread','rangezero','rangeport','rangent','rangepoint','rangeflags','vervolume' -and
                        $report -cne (Get-Content "$Folder/expected.txt")) {
                        $recordFailures.Add($Opt)
                    }
                    # X/Y/Z have equal advances in IB16. The auxiliary Server
                    # measures different widths. Keep the complete Server trace.
                    if ($Opt -eq 'txmaxwrap' -and $Auxiliary -and $serverSystem -and
                        $Guest -eq 'x86_64' -and $Locale -eq 'en-US' -and
                        $report -cne (Get-Content "$Folder/observed.txt")) {
                        $recordFailures.Add($Opt)
                    }
                    if ($Opt -eq 'editwatch') {
                        # Three final states plus four fields per callback.
                        if ($words -lt 19 -or $words -gt 95 -or ($words - 15) % 4) {
                            throw 'Invalid edit notification trace'
                        }
                    } elseif ($words -ne $sizes[$Opt]) {
                        throw "Incomplete $Opt probe"
                    }
                    if ((($serverSystem -and $Guest -eq 'x86_64') -or $armRename) -and $Opt -eq 'msiidentity' -and
                        $report -cne (Get-Content "$Folder/observed.txt")) {
                        $recordFailures.Add($Opt)
                    }
                    if ((($serverSystem -and $Guest -eq 'x86_64') -or $armRename) -and
                        $Opt -in 'editlf','editpoint','editmutate','editwatch','ucrtpivot','mspivot','edittabs','editformat','ucrtfold','msfold','ucrtcnt','mscnt','ucrtlex','mslex','ucrtbytes','msbytes','ucrtlimits','mslimits','ucrtends','msends','rangeattach','rangedrain' -and
                        $report -cne (Get-Content "$Folder/$expectedCrt")) {
                        $recordFailures.Add($Opt)
                    }
                    continue
                }
                if ($Opt -in 'ucrtdigit','msdigit') {
                    if ($serverSystem -and $Guest -eq 'x86_64' -and
                        $report -cne (Get-Content "$Folder/expected.txt")) {
                        $recordFailures.Add($Opt)
                    }
                    if ($report.Split(' ')[95] -ne '87') { throw 'Incomplete wide number record' }
                    continue
                }
                if ($Opt -in 'ucrtorder','msorder','ucrtcmp','ucrtsize','mssize','ucrtdtor') {
                    $lengths = @{ ucrtorder=83; msorder=83; ucrtcmp=85; ucrtsize=60; mssize=60; ucrtdtor=26 }
                    if ([int]$report.Split(' ')[95] -ne $lengths[$Opt]) {
                        throw "Incomplete $Opt callback or allocation record"
                    }
                    $trace = if ($Opt -eq 'ucrtcmp') { 'observed' } else { 'expected' }
                    if ($serverSystem -and $Guest -eq 'x86_64' -and
                        $report -cne (Get-Content "$Folder/$trace.txt")) {
                        $recordFailures.Add($Opt)
                    }
                    continue
                }
                if ($Opt -in 'ucrtedge','msedge','ucrtcopy','mscopy','ucrtcase','mscase','ucrtclear') {
                    $lengths = @{ ucrtedge=88; msedge=88; ucrtcopy=81; mscopy=72; ucrtcase=68; mscase=46; ucrtclear=95 }
                    if ([int]$report.Split(' ')[95] -ne $lengths[$Opt]) {
                        throw "Incomplete $Opt string or integer record"
                    }
                    if ((($serverSystem -and $Guest -eq 'x86_64') -or $armRename) -and
                        $report -cne (Get-Content "$Folder/$expectedCrt")) {
                        $recordFailures.Add($Opt)
                    }
                    continue
                }
                if ($Opt -in 'ucrtnum','msnum','ucrtfmt','msfmt','ucrtbad') {
                    $numbers = @{ ucrtnum=92; msnum=70; ucrtfmt=80; msfmt=40; ucrtbad=55 }
                    if ([int]$report.Split(' ')[95] -ne $numbers[$Opt]) {
                        throw "Incomplete $Opt conversion record"
                    }
                    if (($Opt -in 'ucrtfmt','msfmt' -or ($serverSystem -and $Guest -eq 'x86_64')) -and
                        $report -cne (Get-Content "$Folder/expected.txt")) {
                        $recordFailures.Add($Opt)
                    }
                    continue
                }
                if ($Opt -eq 'ownshown') {
                    if ($serverSystem -and $Guest -eq 'x86_64' -and
                        $report -cne (Get-Content "$Folder/expected.txt")) {
                        $recordFailures.Add($Opt)
                    }
                    if ($report.Split(' ')[95] -ne '66') { throw 'Incomplete modal activation record' }
                    continue
                }
                if ($Opt -eq 'classcolor') {
                    if ($serverSystem -and $Guest -eq 'x86_64' -and
                        $report -cne (Get-Content "$Folder/expected.txt")) {
                        $recordFailures.Add($Opt)
                    }
                    if ($report.Split(' ')[95] -ne '79') { throw 'Incomplete system brush record' }
                    continue
                }
                if ($Opt -eq 'ownfocus') {
                    if ($serverSystem -and $Guest -eq 'x86_64' -and
                        $report -cne (Get-Content "$Folder/observed.txt")) {
                        $recordFailures.Add($Opt)
                    }
                    if ($report.Split(' ')[95] -ne '43') { throw 'Incomplete dialog focus record' }
                    continue
                }
                if ($Opt -eq 'ownerbox') {
                    if ($serverSystem -and $Guest -eq 'x86_64' -and
                        $report -cne (Get-Content "$Folder/observed.txt")) {
                        $recordFailures.Add($Opt)
                    }
                    if ($report.Split(' ')[95] -ne '57') { throw 'Incomplete dialog owner record' }
                    continue
                }
                if ($Opt -eq 'dlgname') {
                    # Extension display settings and invalid-name errors
                    # can vary. Check the observed profile separately.
                    if ($report.Split(' ')[95] -ne '94') {
                        throw 'Incomplete GetFileTitle record'
                    }
                    if ($serverSystem -and $Guest -eq 'x86_64' -and
                        $report -cne (Get-Content "$Folder/expected.txt")) {
                        $recordFailures.Add($Opt)
                    }
                    continue
                }
                if ($Opt -in 'ucrtheap','ucrttext','ucrtargs','ucrtenv','ucrtio','ucrtfile','ucrtseek','ucrtexit','ucrtworker','crtlegacy') {
                    if ($report -cne (Get-Content "$Folder/expected.txt")) {
                        Write-Warning "$Opt CRT mismatch"
                        $recordFailures.Add($Opt)
                    }
                    continue
                }
                # Keep first observations independent from Linux outputs.
                # These probes verify their own prerequisites. Do not print
                # any names or environment values on the Windows reference.
                if ($Opt -in $showProbes) {
                    $rows = @(Get-Content "$Folder/observed.txt")
                    if ($rows.Count -ne 8 -or $report -cne $rows[$visit - 1]) {
                        throw "$Opt visit=$visit startup display mismatch"
                    }
                    continue
                }

                # Keep the raw report in the log. Atom allocation and
                # submenu handle values depend on the desktop session.
                if ($Opt -in @('mrclass0','mrclass1','mrclass2','mrclass3')) {
                    $words = $report.Split(' ')
                    if ([uint32]$words[0] -lt 49152 -or [uint32]$words[0] -gt 65535) { throw "$Opt atom" }
                    $words[0] = '1'
                    $report = $words -join ' '
                } elseif ($Opt -in @('mrbase','mrload3','mrload4','mrload7','mrload8','mrload11')) {
                    $words = $report.Split(' ')
                    if ([uint32]$words[42] -le 65535 -or [uint32]$words[42] -ge 4294967295) { throw "$Opt menu" }
                    $words[42] = '1'
                    $report = $words -join ' '
                }
                if ($Opt -eq 'awjp') {
                    # The English runners skip this case. Retain the full
                    # Japanese observation and check the byte-count floor.
                    $bytes = $report.Split(' ')
                    if ($bytes[95] -ne '71' -or $bytes[5] -notin @('5','6') -or
                        $bytes[6] -notin @('5','6')) { throw "$Opt CP932 length" }
                    continue
                }
                if ($Opt -eq 'txjp') {
                    $bytes = $report.Split(' ')
                    if ($bytes[95] -ne '9' -or $bytes[0] -ne '1' -or
                        $bytes[3] -ne $bytes[4] -or $bytes[7] -ne '1' -or
                        $bytes[8] -ne '1') { throw "$Opt CP932 rendering" }
                    continue
                }
                if ($Opt -eq 'cajp') {
                    $bytes = $report.Split(' ')
                    if ($bytes[95] -ne '78' -or ($bytes[27..29] -join ' ') -ne '1 1 9' -or
                        ($bytes[30..39] -join ' ') -ne '147 250 150 123 76 97 98 101 108 0' -or
                        ($bytes[40..48] -join ' ') -ne '7 26085 26412 76 97 98 101 108 0' -or
                        ($bytes[52..62] -join ' ') -ne '147 250 150 123 65 0 3 26085 26412 65 0') {
                        throw "$Opt CP932 class or title"
                    }
                    continue
                }
                if ($Opt -eq 'cqjp') {
                    $words = $report.Split(' ')
                    # Keep every queue observation until a Japanese target
                    # is available. Check that both pairs reached the W proc.
                    if (($words[0..5] -join ' ') -ne '1 258 26085 1 258 26412' -or
                        [uint32]$words[95] -lt 6 -or [uint32]$words[95] -gt 95) {
                        throw "$Opt CP932 byte pairs"
                    }
                    continue
                }
                if ($Opt -eq 'volnames') {
                    # Select a single volume policy before examining any
                    # change notifications or allocation measurements.
                    if ($report -ceq (Get-Content "$Folder/expected.txt")) {
                        $storage.LongOnly = $true
                    } elseif ($report -ceq (Get-Content "$Folder/aliases.txt")) {
                        $storage.LongOnly = $false
                    } else {
                        throw 'Unexpected alternate names or FindExInfoBasic output'
                    }
                    Write-Host "$Guest long names only = $($storage.LongOnly)"
                    continue
                }
                $basis = if ($Opt -eq 'lcnames' -and $Locale -eq 'ja-JP') { 'japanese' } else { 'observed' }
                # Before the first transfer a newly opened file was either
                # signaled or nonsignaled. Compare the whole 96-word trace.
                if ($Opt -eq 'iostate' -and [BitConverter]::ToUInt32($raw,0) -eq 0) {
                    $basis = 'signaled'
                    Write-Host "$Guest iostate initial file was signaled"
                }
                if ($Opt -in 'handlelife','memstream','memseek','linkedit','longfile','findpaths','shltext','shljoin','shldirs','cchfile','cchroot','cchjoin','cchalloc','iconmono','iconcolor','iconplanes','iconcoverage','icontransfer','msilevel','msifeaturetext','msiattrbase','msiattrinfo','msipooltext','timerdispatch','poolwork','pooltimer','poolwait','poolcancel','regwait','timerqueue','timercadence') { $basis = 'expected' }
                if ($Opt -eq 'startwide' -and (Get-WinSystemLocale).TextInfo.ANSICodePage -eq 932) {
                    $basis = 'expected'
                }
                # Window destruction delivered an extra LBN_KILLFOCUS on
                # Server 2025. Do not silently accept either event stream.
                # Server and client also differed in the last error after
                # minimizing and in a flag reported when restoring size.
                # The Server desktop also allowed the test popup to enter
                # the foreground. Preserve both complete observations.
                if ($serverSystem -and $Opt -in @('lbspace','wqclose','wqhide','wqmaxlog','wqcloselog',
                    'wractive','wrdeactivate','wrminactive','wropen','wrclose','wrcloseactive','wrhideclose','wrforceactive','wrrestore','wrmax','wrmaxmin','wrmaxinactive','wrmaxhide','wrrepeat','wrnormal','wrpshow','wrpmin','wrpicon','wrpmax','wrpback','wrpflag','wrphide','wrpzoom','wrpopen','wrmaxinfo','wrmaxcustom','wrmaxold',
                    'dzmetric48','dzmetric72','dzmetric110','wybase','wyzero','wyzoom','wycycle','wykeep','wyfrommin','wyfrommax','wylow','wyactive','wyhidden','wyskip',
                    'ncmsgmain3','ncmsgtitle3','ncmsgfixed3','ncmsgraw3','ncmsgtool3','dmbase','dmstep58','dmstep68','dmstep78','dmstep88','dmstep98','dmstep108','dmstep118','dmstep128','dmstep138','dmstep148','dmstep158','dmstep168','dmstep178','dmstep188','dmstep198','dmstep208','dmstep218','dmstep228','dmstep238','dmstep248','dmstep258','dmstep268','dmstep278','dmstep288','dmstep298','dmstep308','dmstep318','dmstep328','dmstep338','dmstep348','dmstep358','dmstep368','dmstep378')) {
                    $basis = 'server'
                }
                # A failed NtQueryAttributesFile left its previous output
                # untouched on the original volume. Both workspace runners
                # cleared the sampled BASIC fields. Match one entire trace.
                if ($Opt -eq 'ntpath' -and [BitConverter]::ToUInt32($raw,116) -eq 0) {
                    $basis = 'cleared'
                    Write-Host "$Guest ntpath failed query cleared BASIC fields"
                }
                if ($Opt -eq 'ntattr' -and [BitConverter]::ToUInt32($raw,8) -eq 0x55555555) {
                    $basis = 'expected'
                }
                # Keep the returned status and all side effects in the
                # comparison, including both recorded IO_STATUS_BLOCK fields.
                if ($serverScan -and $volume.DriveFormat -eq 'NTFS' -and
                    $Opt -in @('scanmask','scanbounds') -and
                    $report -ceq (Get-Content "$Folder/preserved.txt")) {
                    $basis = 'preserved'
                    Write-Host "$Guest $Opt failed directory query preserved IO_STATUS_BLOCK"
                }
                if ($Opt -in @('ntrename','renameroot') -and
                    ($serverSystem -or ($armRename -and $volume.DriveFormat -eq 'NTFS'))) {
                    if ($report -ceq (Get-Content "$Folder/preserved.txt")) {
                        $basis = 'preserved'
                        Write-Host "$Guest $Opt failed rename preserved IO_STATUS_BLOCK"
                    }
                }
                if (!$storage.LongOnly -and $clusterAliases.ContainsKey($Opt)) {
                    $basis = 'cluster-aliases'
                    $expectedRecord = $clusterAliases[$Opt]
                } elseif ($storage.LongOnly -and $longTraces.ContainsKey($Opt)) {
                    $basis = 'long-names'
                    $expectedRecord = $longTraces[$Opt]
                } else {
                    $expectedRecord = Get-Content "$Folder/$basis.txt"
                }
                if ($report -cne $expectedRecord) {
                    # A Server NTFS read at EOF may fail immediately instead
                    # of returning IO_PENDING. ReadFileEx can also report
                    # EOF before queuing an APC. Record both attempts, including
                    # whether we actually exercised the asynchronous branch.
                    if ($Auxiliary -and $serverSystem -and $Guest -eq 'x86_64' -and
                        $volume.DriveFormat -eq 'NTFS' -and
                        $Opt -in 'qdeofbatch','qceof','ioeof','ioend','iosend','exerrors' -and
                        $basis -eq 'observed' -and $report -ceq (Get-Content "$Folder/immediate.txt")) {
                        if ($Attempt -eq 2) {
                            # The single-read probes still require the full
                            # completion record. Do not accept a missing notification.
                            if ($Opt -ne 'qdeofbatch') {
                                Write-Warning "$Guest $Opt $Hash completion unverified after two immediate EOF returns"
                                $recordFailures.Add($Opt)
                                return
                            }
                            Write-Warning "$Guest $Opt $Hash immediate EOF twice, queued path unverified on this server"
                            return
                        }
                        if ($Attempt -ne 1) { throw 'Unexpected EOF probe attempt' }
                        Write-Warning "$Guest $Opt $Hash immediate EOF, checking a fresh file"
                        Invoke-RecordProbe -Opt $Opt -Path $Path -Hash $Hash -Folder $Folder -Attempt 2
                        return
                    }
                    # On the disposable Windows desktop we once saw WM_PASTE
                    # delete the selection without inserting our fixture.
                    # Retain the trace and require a fresh exact match. No
                    # alternate result is accepted, even on the last try.
                    # editcread has a separate complete observation where
                    # copying the read-only selection left the original text.
                    if ($Auxiliary -and $DisposableClipboard -and $Attempt -lt 3 -and
                        (($Opt -in @('editsecret','editpaste','editpastekey','editclog') -and
                          $report -ceq (Get-Content "$Folder/deleted-only.txt")) -or
                         ($serverSystem -and $Guest -eq 'x86_64' -and
                          $Opt -in @('editpaste','editclimit') -and
                          $report -ceq (Get-Content "$Folder/first-deleted.txt")) -or
                         # One Server run repeated the third six words at
                         # the fourth paste. Retry only that complete trace.
                         ($serverSystem -and $Guest -eq 'x86_64' -and $Opt -eq 'editpaste' -and
                          $report -ceq (Get-Content "$Folder/fourth-repeated.txt")) -or
                         # Job 163991737277 observed a different window
                         # twice after close. Preserve the full report,
                         # then require an exact match in a fresh process.
                         ($serverSystem -and $Guest -eq 'x86_64' -and $Opt -eq 'cliprepeat' -and
                          $report -ceq (Get-Content "$Folder/foreign-window.txt")) -or
                         # Job 163647445362 reported zero length, text hash
                         # and selection for the ninth paste only.
                         ($serverSystem -and $Guest -eq 'x86_64' -and $Opt -eq 'editpaste' -and
                          $report -ceq (Get-Content "$Folder/ninth-deleted.txt")) -or
                         # On one disposable Server host, only the final paste
                         # removed text without inserting the clipboard contents.
                         ($serverSystem -and $Guest -eq 'x86_64' -and
                          $Opt -in @('editcread','editpaste') -and
                          $report -ceq (Get-Content "$Folder/last-deleted.txt")) -or
                         ($Opt -eq 'editcread' -and $report -ceq (Get-Content "$Folder/unchanged.txt")))) {
                        Write-Warning "$Guest $Opt $Hash transient clipboard trace, attempt=$Attempt"
                        Start-Sleep -Milliseconds (120 * $Attempt)
                        Invoke-RecordProbe -Opt $Opt -Path $Path -Hash $Hash -Folder $Folder -Attempt ($Attempt + 1)
                        return
                    }
                    # The auxiliary ARM64 guest also emitted a full trace
                    # with NUL as the first ANSI byte on empty TMP. Keep
                    # the complete observation rather than masking fields.
                    if ($Auxiliary -and $Guest -eq 'aarch64' -and $Opt -in @('temppad','tempempty') -and
                        $report -ceq (Get-Content "$Folder/arm-empty.txt")) {
                        Write-Warning "$Guest $Opt alternate empty TMP ANSI result"
                        continue
                    }
                    # A zero NT delay can yield even in this one-guest-thread
                    # probe. Preserve both full observations on this auxiliary
                    # host. The APC order, consumption and every wait stay exact.
                    if ($Auxiliary -and !$serverSystem -and $Guest -eq 'aarch64' -and
                        $Locale -eq 'en-US' -and $Opt -eq 'apcnt' -and $basis -eq 'observed') {
                        $yielded = $expectedRecord.Split(' ')
                        if ($yielded.Length -ne 96 -or $yielded[0] -cne '1073741860' -or
                            $yielded[95] -cne '19') { throw 'Invalid NT delay control' }
                        $yielded[0] = '0'
                        if ($report -ceq ($yielded -join ' ')) {
                            Write-Warning "$Guest $Opt zero NT delay returned STATUS_SUCCESS"
                            continue
                        }
                    }
                    # A synthesized WM_QUIT can span a timer tick after
                    # the last ordinary message. Preserve the raw record
                    # and allow only that one boolean in auxiliary runs.
                    if ($Auxiliary -and $Opt -in $cqProbes) {
                        $elapsed = $expectedRecord.Split(' ')
                        if ($elapsed[53] -ne '18' -or $elapsed[58] -ne '1' -or
                            $elapsed[95] -ne '59') { throw 'Invalid WM_QUIT control' }
                        $elapsed[58] = '0'
                        if ($report -ceq ($elapsed -join ' ')) {
                            Write-Warning "$Guest $Opt WM_QUIT time differed from GetMessageTime"
                            continue
                        }
                    }
                    if ($Auxiliary -and $volume.DriveFormat -eq 'NTFS' -and
                        ($Opt -in $ruProbes -or $Opt -in $rwProbes -or $Opt -in $rkProbes) -and
                        (Test-InchikiGrowth $Opt $expectedRecord $report -ServerTrace:($serverSystem -and $Guest -eq 'x86_64'))) {
                        Write-Warning "$Guest $Opt allocation differed before last close ($basis)"
                        $variableGrowth.Add($Opt)
                        continue
                    }
                    Write-Warning "$Guest $Opt result mismatch ($basis)"
                    $recordFailures.Add($Opt)
                }
            } finally {
                $p.Dispose()
                $memory.Dispose()
            }
        }
    } finally {
        $dir.Delete($true)
    }
}

# A Windows sharing violation can transiently survive WaitForExit. Keep
# the original program path blocked in both directions and never retry a
# launch, a hash check, an access denial or a test assertion.
# ERROR_SHARING_VIOLATION is HRESULT 0x80070020 (signed Int32 -2147024864).
function Remove-InchikiRecordImage([string]$ImagePath, [int]$Retries = 8) {
    for ($attempt = 0; ; $attempt++) {
        try {
            [IO.File]::Delete($ImagePath)
            return
        } catch {
            $reason = $_.Exception.GetBaseException()
            if ($reason -isnot [IO.IOException] -or $reason.HResult -ne -2147024864 -or
                $attempt -ge $Retries) { throw }
            Start-Sleep -Milliseconds (50 * ($attempt + 1))
        }
    }
}

# One program path for all record probes avoids updating Windows policy
# twice per executable. Recheck both active filters before every launch.
$profiles = @(Get-NetFirewallProfile -PolicyStore ActiveStore)
if ($profiles.Count -ne 3 -or ($profiles | Where-Object Enabled -ne True)) {
    throw 'Windows Firewall must be enabled'
}
$storage = @{ LongOnly = $null }
$longTraces = @{}
foreach ($entry in Get-Content "$PSScriptRoot/long-names.tsv") {
    $item = $entry.Split([char]9)
    if ($item.Count -ne 2 -or $item[0] -notin $wordProbes -or
        $longTraces.ContainsKey($item[0]) -or $item[1] -cnotmatch '^\d+( \d+){95}$') {
        throw 'Invalid volume trace'
    }
    $longTraces[$item[0]] = $item[1]
}
if ($longTraces.Count -ne 135 -or $wordProbes[0] -ne 'volnames') {
    throw 'Missing volume traces or detection probe'
}
$clusterAliases = @{}
foreach ($entry in Get-Content "$PSScriptRoot/cluster-volumes.tsv") {
    $item = $entry.Split([char]9)
    if ($item.Count -ne 3 -or $item[0] -notin $rkProbes -or $longTraces.ContainsKey($item[0]) -or
        $item[1] -cnotmatch '^[0-9]+( [0-9]+){95}$' -or
        ($item[2] -ne '=' -and $item[2] -cnotmatch '^[0-9]+( [0-9]+){95}$')) {
        throw 'Invalid cluster trace'
    }
    $longTraces[$item[0]] = $item[1]
    $clusterAliases[$item[0]] = if ($item[2] -eq '=') { $item[1] } else { $item[2] }
}
if ($clusterAliases.Count -ne 48 -or $rkProbes.Count -ne 48) { throw 'Missing cluster traces' }
Confirm-InchikiGrowthSamples $longTraces
$variableGrowth = [Collections.Generic.List[string]]::new()
$stage = [IO.Directory]::CreateTempSubdirectory('inchiki-record-')
$path = Join-Path $stage.FullName 'record.exe'
$volume = [IO.DriveInfo]::new([IO.Path]::GetPathRoot($stage.FullName))
Write-Host "$Guest reference file system $($volume.DriveFormat)"
$recordFailures = [Collections.Generic.List[string]]::new()
$rules = @()
try {
    foreach ($direction in 'Outbound','Inbound') {
        $rules += New-NetFirewallRule -DisplayName "Inchiki record $direction" -Direction $direction -Program $path -Action Block -Profile Any
    }
    # A denied delete must still fail after the retry budget. Exercise
    # this on a non-executable file in this run's private staging directory.
    $lockedPath = Join-Path $stage.FullName 'removal.tmp'
    $lock = [IO.File]::Open($lockedPath, 'CreateNew', 'Write', 'None')
    try {
        try {
            Remove-InchikiRecordImage $lockedPath 1
            throw 'record cleanup removed an exclusively open file'
        } catch {
            if ($_.Exception.GetBaseException().HResult -ne -2147024864) { throw }
        }
    } finally {
        $lock.Dispose()
    }
    Remove-InchikiRecordImage $lockedPath
    if ([IO.File]::Exists($lockedPath)) { throw 'record cleanup left a released file' }
    $registryFixture = 'HKCU:\Software\InchikiBox-NtKey-7E16'
    $boxFailures = [Collections.Generic.List[string]]::new()
    foreach ($opt in $wordProbes) {
        if ($opt -in @('awjp','txjp','cajp','cqjp') -and ($Locale -ne 'ja-JP' -or (Get-WinSystemLocale).Name -ne 'ja-JP')) {
            Write-Host "$Guest $opt requires the Japanese reference"
            continue
        }
        if ($opt -in $registryProbes -and (Test-Path -LiteralPath $registryFixture)) {
            throw 'Registry probe needs an unused disposable key'
        }
        $folder = "tests/$opt"
        $name = "$Guest.exe"
        $file = (Resolve-Path "$folder/$name").Path
        $hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant()
        if ((Get-Content "$folder/SHA256SUMS") -cnotcontains "$hash  $name") { throw $opt }
        [IO.File]::Copy($file, $path, $false)
        # Hold a read-only share from the second digest through process exit.
        $guard = [IO.File]::Open($path, 'Open', 'Read', 'Read')
        try {
            if ((Get-FileHash -InputStream $guard -Algorithm SHA256).Hash.ToLowerInvariant() -cne $hash) {
                throw "$opt staging mismatch"
            }
            if ($opt -in 'tray','traysetup','deskpack','dispatch','stamp') {
                & "$PSScriptRoot/$opt/reference.ps1" -Guest $Guest -Program $path -Digest $hash -Block $rules.Name
            } else {
                Invoke-RecordProbe -Opt $opt -Path $path -Hash $hash -Folder $folder
                if ($opt -in $registryProbes -and (Test-Path -LiteralPath $registryFixture)) {
                    throw "$opt registry fixture remaining"
                }
            }
        } finally {
            $guard.Dispose()
        }
        Remove-InchikiRecordImage $path
        if ($opt -eq $bxProbes[-1] -and $boxFailures.Count) {
            throw ("Dialog observation failed for " + ($boxFailures -join ', '))
        }
    }
    if ($variableGrowth.Count) {
        Write-Host ("Auxiliary allocation differences: " + ($variableGrowth -join ', '))
    }
    if ($recordFailures.Count) {
        throw ("Windows record mismatch in " + ($recordFailures -join ', '))
    }
} finally {
    try {
        if ([IO.File]::Exists($path)) { Remove-InchikiRecordImage $path }
        $stage.Delete($true)
    } finally {
        foreach ($rule in $rules) { Remove-NetFirewallRule -Name $rule.Name }
    }
}
} finally {
    Exit-InchikiWorkspace $inchikiPriorTemp
}

$fn=50;

outputcap();

module topcap(){
difference(){
    union(){
blib(5,73,23,2);
translate([0,0,2])translate([1.5,1.5,0])blib(5,70,20,3);
   
    
}
 translate([3,3,2])blib(5,67,17,4);
translate([11.5,11.5,0])cylinder(d=11,h=15);
translate([11.5,31.5,0])cylinder(d=6.5,h=15);
translate([11.5,48.5,0])cylinder(d=6.5,h=15);
translate([11.5,68,0])hull(){cylinder(d=5,h=10);translate([0,20,0])cylinder(d=5,h=10);}
}
}

module blib(rad,w,d,h){
hull(){
    
   translate([rad,rad,0])cylinder(r=rad,h=h);
    translate([rad,w-rad,0])cylinder(r=rad,h=h);
    translate([d-rad,w-rad,0])cylinder(r=rad,h=h);
    translate([d-rad,rad,0])cylinder(r=rad,h=h);
}

}

module outputcap(){
difference(){union(){
cube([20,24,2]);
translate([10,12,2])cylinder(d=15,h=3);
}
translate([10,12,2])cylinder(d=12,h=4);
hull(){
translate([8.75,12,-0.010])cylinder(d=2.7,h=5);
translate([11.25,12,-0.010])cylinder(d=2.7,h=5);
}
translate([3,3,-0.010])cylinder(d1=4.7,d2=2,h=2.2);
translate([15.5,20.5,-0.010])cylinder(d1=4.7,d2=2,h=2.2);
}
}
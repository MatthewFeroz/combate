window.FRAME_DATA={
 "ticksPerSecond":60,
 "health":160,
 "stamina":100,
 "sweep":{"from":0.62,"to":3.02,"step":0.01},
 "controls":[
  {"token":"Left","solo":"A","p1":"A","p2":"Left","pad":"Left"},
  {"token":"Right","solo":"D","p1":"D","p2":"Right","pad":"Right"},
  {"token":"Back","solo":"Back","p1":"Back","p2":"Back","pad":"Back"},
  {"token":"Forward","solo":"Forward","p1":"Forward","p2":"Forward","pad":"Forward"},
  {"token":"Far","solo":"W","p1":"W","p2":"Up","pad":"Up"},
  {"token":"Near","solo":"S","p1":"S","p2":"Down","pad":"Down"},
  {"token":"Guard","solo":"Space","p1":"Space","p2":"L","pad":"RB or RT"},
  {"token":"Crouch","solo":"L Shift","p1":"L Shift","p2":"R Shift or ;","pad":"LT"},
  {"token":"Jab","solo":"J","p1":"F","p2":"J","pad":"X"},
  {"token":"Cross","solo":"K","p1":"G","p2":"K","pad":"Y"},
  {"token":"Low","solo":"U","p1":"V","p2":"N","pad":"A"},
  {"token":"Kick","solo":"I","p1":"B","p2":"M","pad":"B"},
  {"token":"Throw","solo":"L","p1":"R","p2":"U","pad":"LB"},
  {"token":"Sidestep","solo":"W or S","p1":"W or S","p2":"Up or Down","pad":"Up or Down"}
 ],
 "fighters":[
  {"id":1,"slug":"grappler","name":"Grappler","kg":72,"height":1.77,"lead":"left","delay":0,
   "groups":[
    {"id":"strikes","title":"Strikes","moves":[
        {"slug":"jab","name":"Jab","image":"moves/1-jab.webp","clip":"moves/1-jab.mp4","context":"","input":[["Jab"]],
         "timings":[
          {"label":"Startup","value":"9","tone":"startup","sub":""},
          {"label":"Active","value":"10-12","tone":"active","sub":"3 F"},
          {"label":"Recovery","value":"12","tone":"recovery","sub":""},
          {"label":"Total","value":"24","tone":"","sub":""},
          {"label":"On hit","value":"+1","tone":"plus","sub":"+1 to +2"},
          {"label":"On block","value":"-4","tone":"minus","sub":""}
         ],
         "details":[
          {"label":"Damage","value":"25.0","tone":"","sub":"13.7 to 26.8"},
          {"label":"Stun hit / block","value":"15 / 10","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"4 / 3","tone":"","sub":""},
          {"label":"Level","value":"High","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"4","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.25 m","tone":"","sub":""},
          {"label":"Sample","value":"1.12 m","tone":"","sub":"contact F10"}
         ],
         "notes":[]},
        {"slug":"cross","name":"Cross","image":"moves/1-cross.webp","clip":"moves/1-cross.mp4","context":"","input":[["Cross"]],
         "timings":[
          {"label":"Startup","value":"16","tone":"startup","sub":""},
          {"label":"Active","value":"17-20","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"21","tone":"recovery","sub":""},
          {"label":"Total","value":"41","tone":"","sub":""},
          {"label":"On hit","value":"+1","tone":"plus","sub":""},
          {"label":"On block","value":"-11","tone":"minus","sub":"-11 to -10"}
         ],
         "details":[
          {"label":"Damage","value":"99.7","tone":"","sub":"34.4 to 99.7"},
          {"label":"Stun hit / block","value":"24 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"High","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"12","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.26 m","tone":"","sub":""},
          {"label":"Sample","value":"1.22 m","tone":"","sub":"contact F18"}
         ],
         "notes":[]},
        {"slug":"body-cross","name":"Body cross","image":"moves/1-body-cross.webp","clip":"moves/1-body-cross.mp4","context":"","input":[["Crouch","Cross"]],
         "timings":[
          {"label":"Startup","value":"16","tone":"startup","sub":""},
          {"label":"Active","value":"17-20","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"21","tone":"recovery","sub":""},
          {"label":"Total","value":"41","tone":"","sub":""},
          {"label":"On hit","value":"+1","tone":"plus","sub":"+1 to +2"},
          {"label":"On block","value":"-11","tone":"minus","sub":"-11 to -10"}
         ],
         "details":[
          {"label":"Damage","value":"47.2","tone":"","sub":"23.8 to 49.3"},
          {"label":"Stun hit / block","value":"24 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"Mid","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Gets hit","tone":"","sub":""},
          {"label":"Stamina","value":"11","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.27 m","tone":"","sub":""},
          {"label":"Sample","value":"1.22 m","tone":"","sub":"contact F18"}
         ],
         "notes":[]},
        {"slug":"lead-hook","name":"Lead hook","image":"moves/1-lead-hook.webp","clip":"moves/1-lead-hook.mp4","context":"","input":[["Back","Jab"]],
         "timings":[
          {"label":"Startup","value":"12","tone":"startup","sub":""},
          {"label":"Active","value":"13-16","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"16","tone":"recovery","sub":""},
          {"label":"Total","value":"32","tone":"","sub":""},
          {"label":"On hit","value":"0","tone":"even","sub":"0 to +3"},
          {"label":"On block","value":"-6","tone":"minus","sub":"-6 to -3"}
         ],
         "details":[
          {"label":"Damage","value":"25.1","tone":"","sub":"22.2 to 36.0"},
          {"label":"Stun hit / block","value":"19 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"3 / 3","tone":"","sub":""},
          {"label":"Level","value":"High","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"8","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.07 m","tone":"","sub":""},
          {"label":"Sample","value":"0.86 m","tone":"","sub":"contact F13"}
         ],
         "notes":[]},
        {"slug":"low-kick","name":"Low kick","image":"moves/1-low-kick.webp","clip":"moves/1-low-kick.mp4","context":"","input":[["Low"]],
         "timings":[
          {"label":"Startup","value":"14","tone":"startup","sub":""},
          {"label":"Active","value":"15-19","tone":"active","sub":"5 F"},
          {"label":"Recovery","value":"20","tone":"recovery","sub":""},
          {"label":"Total","value":"39","tone":"","sub":""},
          {"label":"On hit","value":"-5","tone":"minus","sub":"-5 to -3"},
          {"label":"On block","value":"-11","tone":"minus","sub":"-11 to -9"}
         ],
         "details":[
          {"label":"Leg injury","value":"13.9","tone":"","sub":"No health loss"},
          {"label":"Stun hit / block","value":"19 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"Low","tone":"","sub":""},
          {"label":"Guard","value":"Crouching","tone":"","sub":""},
          {"label":"Crouch","value":"Gets hit","tone":"","sub":""},
          {"label":"Stamina","value":"10","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.71 m","tone":"","sub":""},
          {"label":"Sample","value":"1.22 m","tone":"","sub":"contact F15"}
         ],
         "notes":[]},
        {"slug":"body-kick","name":"Body kick","image":"moves/1-body-kick.webp","clip":"moves/1-body-kick.mp4","context":"","input":[["Kick"]],
         "timings":[
          {"label":"Startup","value":"21","tone":"startup","sub":""},
          {"label":"Active","value":"22-26","tone":"active","sub":"5 F"},
          {"label":"Recovery","value":"25","tone":"recovery","sub":""},
          {"label":"Total","value":"51","tone":"","sub":""},
          {"label":"On hit","value":"-4","tone":"minus","sub":"-4 to -3"},
          {"label":"On block","value":"-16","tone":"minus","sub":"-16 to -14"}
         ],
         "details":[
          {"label":"Damage","value":"68.4","tone":"","sub":"32.8 to 75.0"},
          {"label":"Stun hit / block","value":"24 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"Mid","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Gets hit","tone":"","sub":""},
          {"label":"Stamina","value":"15","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.59 m","tone":"","sub":""},
          {"label":"Sample","value":"1.22 m","tone":"","sub":"contact F23"}
         ],
         "notes":[]},
        {"slug":"push-kick","name":"Push kick","image":"moves/1-push-kick.webp","clip":"moves/1-push-kick.mp4","context":"","input":[["Forward","Kick"]],
         "timings":[
          {"label":"Startup","value":"17","tone":"startup","sub":""},
          {"label":"Active","value":"18-22","tone":"active","sub":"5 F"},
          {"label":"Recovery","value":"21","tone":"recovery","sub":""},
          {"label":"Total","value":"43","tone":"","sub":""},
          {"label":"On hit","value":"-1","tone":"minus","sub":"-1 to +1"},
          {"label":"On block","value":"-12","tone":"minus","sub":"-12 to -10"}
         ],
         "details":[
          {"label":"Damage","value":"13.8","tone":"","sub":"7.6 to 29.7"},
          {"label":"Stun hit / block","value":"24 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"Mid","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Gets hit","tone":"","sub":""},
          {"label":"Stamina","value":"11","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.51 m","tone":"","sub":""},
          {"label":"Sample","value":"1.32 m","tone":"","sub":"contact F18"}
         ],
         "notes":[]},
        {"slug":"short-knee","name":"Short knee","image":"moves/1-short-knee.webp","clip":"moves/1-short-knee.mp4","context":"","input":[["Back","Low"]],
         "timings":[
          {"label":"Startup","value":"11","tone":"startup","sub":""},
          {"label":"Active","value":"12-15","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"17","tone":"recovery","sub":""},
          {"label":"Total","value":"32","tone":"","sub":""},
          {"label":"On hit","value":"+5","tone":"plus","sub":"+4 to +5"},
          {"label":"On block","value":"-7","tone":"minus","sub":""}
         ],
         "details":[
          {"label":"Damage","value":"28.2","tone":"","sub":"15.4 to 35.3"},
          {"label":"Stun hit / block","value":"24 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"Mid","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Gets hit","tone":"","sub":""},
          {"label":"Stamina","value":"9","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 0.85 m","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"contact F13"}
         ],
         "notes":[]}
    ]},
    {"id":"strings","title":"Linked punches","moves":[
        {"slug":"jab-jab","name":"1-1","image":"moves/1-jab-jab.webp","clip":"moves/1-jab-jab.mp4","context":"Jab finish","input":[["Jab"],["Jab"]],
         "timings":[
          {"label":"Startup","value":"8","tone":"startup","sub":""},
          {"label":"Active","value":"9-11","tone":"active","sub":"3 F"},
          {"label":"Recovery","value":"12","tone":"recovery","sub":""},
          {"label":"Total","value":"23","tone":"","sub":""},
          {"label":"On hit","value":"-1","tone":"minus","sub":""},
          {"label":"On block","value":"-4","tone":"minus","sub":""}
         ],
         "details":[
          {"label":"Damage","value":"27.5","tone":"","sub":"24.2 to 29.6"},
          {"label":"String damage","value":"52.5","tone":"","sub":"2 punches landed"},
          {"label":"Opening hit / block","value":"0 / 2 F","tone":"","sub":"2-hit combo on hit"},
          {"label":"Stun hit / block","value":"12 / 10","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"4 / 3","tone":"","sub":""},
          {"label":"Level","value":"High","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"4","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.25 m","tone":"","sub":""},
          {"label":"Link","value":"4 to 10 F","tone":"","sub":"after the previous punch connects"},
          {"label":"Sample","value":"1.12 m","tone":"","sub":"contact F10"}
         ],
         "notes":[]},
        {"slug":"jab-cross","name":"1-2","image":"moves/1-jab-cross.webp","clip":"moves/1-jab-cross.mp4","context":"Cross finish","input":[["Jab"],["Cross"]],
         "timings":[
          {"label":"Startup","value":"10","tone":"startup","sub":""},
          {"label":"Active","value":"11-14","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"21","tone":"recovery","sub":""},
          {"label":"Total","value":"35","tone":"","sub":""},
          {"label":"On hit","value":"-12","tone":"minus","sub":""},
          {"label":"On block","value":"-10","tone":"minus","sub":"-11 to -10"}
         ],
         "details":[
          {"label":"Damage","value":"28.7","tone":"","sub":"15.8 to 32.3"},
          {"label":"String damage","value":"53.7","tone":"","sub":"2 punches landed"},
          {"label":"Opening hit / block","value":"1 / 5 F","tone":"","sub":""},
          {"label":"Stun hit / block","value":"10 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"High","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"12","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.25 m","tone":"","sub":""},
          {"label":"Link","value":"4 to 10 F","tone":"","sub":"after the previous punch connects"},
          {"label":"Sample","value":"1.12 m","tone":"","sub":"contact F13"}
         ],
         "notes":[]},
        {"slug":"jab-jab-cross","name":"1-1-2","image":"moves/1-jab-jab-cross.webp","clip":"moves/1-jab-jab-cross.mp4","context":"Cross finish","input":[["Jab"],["Jab"],["Cross"]],
         "timings":[
          {"label":"Startup","value":"11","tone":"startup","sub":""},
          {"label":"Active","value":"12-15","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"21","tone":"recovery","sub":""},
          {"label":"Total","value":"36","tone":"","sub":""},
          {"label":"On hit","value":"-1","tone":"minus","sub":""},
          {"label":"On block","value":"-10","tone":"minus","sub":"-11 to -10"}
         ],
         "details":[
          {"label":"Damage","value":"30.9","tone":"","sub":"20.2 to 33.9"},
          {"label":"String damage","value":"83.5","tone":"","sub":"3 punches landed"},
          {"label":"Opening hit / block","value":"5 / 6 F","tone":"","sub":""},
          {"label":"Stun hit / block","value":"21 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"High","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"12","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.25 m","tone":"","sub":""},
          {"label":"Link","value":"4 to 10 F","tone":"","sub":"after the previous punch connects"},
          {"label":"Sample","value":"1.12 m","tone":"","sub":"contact F14"}
         ],
         "notes":[]},
        {"slug":"jab-cross-jab","name":"1-2-1","image":"moves/1-jab-cross-jab.webp","clip":"moves/1-jab-cross-jab.mp4","context":"Jab finish","input":[["Jab"],["Cross"],["Jab"]],
         "timings":[
          {"label":"Startup","value":"8","tone":"startup","sub":""},
          {"label":"Active","value":"9-11","tone":"active","sub":"3 F"},
          {"label":"Recovery","value":"12","tone":"recovery","sub":""},
          {"label":"Total","value":"23","tone":"","sub":""},
          {"label":"On hit","value":"+1","tone":"plus","sub":"+1 to +2"},
          {"label":"On block","value":"-4","tone":"minus","sub":"-4 to -3"}
         ],
         "details":[
          {"label":"Damage","value":"20.2","tone":"","sub":"18.5 to 22.3"},
          {"label":"String damage","value":"73.9","tone":"","sub":"3 punches landed"},
          {"label":"Opening hit / block","value":"3 / 0 F","tone":"","sub":""},
          {"label":"Stun hit / block","value":"14 / 10","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"4 / 3","tone":"","sub":""},
          {"label":"Level","value":"High","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"4","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.25 m","tone":"","sub":""},
          {"label":"Link","value":"4 to 10 F","tone":"","sub":"after the previous punch connects"},
          {"label":"Sample","value":"1.12 m","tone":"","sub":"contact F10"}
         ],
         "notes":[]}
    ]},
    {"id":"grabs","title":"Grabs","moves":[
        {"slug":"inside-trip","name":"Inside trip","image":"moves/1-inside-trip.webp","clip":"moves/1-inside-trip.mp4","context":"","input":[["Throw"]],
         "timings":[
          {"label":"Startup","value":"11","tone":"startup","sub":""},
          {"label":"Active","value":"12-14","tone":"active","sub":"3 F"},
          {"label":"Recovery","value":"23","tone":"recovery","sub":"on a miss"},
          {"label":"Total","value":"37","tone":"","sub":"on a miss"},
          {"label":"Grip","value":"F12","tone":"grab","sub":""},
          {"label":"Break","value":"8 F","tone":"grab","sub":"Tap Throw after grip or up to 5 F early"},
          {"label":"Release","value":"F34","tone":"grab","sub":""},
          {"label":"Landing","value":"F47","tone":"grab","sub":""},
          {"label":"Advantage","value":"+85","tone":"plus","sub":"you act F51, opponent F136"}
         ],
         "details":[
          {"label":"Damage","value":"14.1","tone":"","sub":"Landing cannot KO"},
          {"label":"Level","value":"Grab","tone":"","sub":""},
          {"label":"Guard","value":"Does not stop it","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"10","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 0.94 m","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":""}
         ],
         "notes":[]},
        {"slug":"turn-throw","name":"Turn throw","image":"moves/1-turn-throw.webp","clip":"moves/1-turn-throw.mp4","context":"","input":[["Back","Throw"]],
         "timings":[
          {"label":"Startup","value":"14","tone":"startup","sub":""},
          {"label":"Active","value":"15-17","tone":"active","sub":"3 F"},
          {"label":"Recovery","value":"26","tone":"recovery","sub":"on a miss"},
          {"label":"Total","value":"43","tone":"","sub":"on a miss"},
          {"label":"Grip","value":"F15","tone":"grab","sub":""},
          {"label":"Break","value":"8 F","tone":"grab","sub":"Tap Throw after grip or up to 5 F early"},
          {"label":"Release","value":"F37","tone":"grab","sub":""},
          {"label":"Landing","value":"F53","tone":"grab","sub":""},
          {"label":"Advantage","value":"+88","tone":"plus","sub":"you act F54, opponent F142"}
         ],
         "details":[
          {"label":"Damage","value":"23.5","tone":"","sub":"Landing cannot KO"},
          {"label":"Level","value":"Grab","tone":"","sub":""},
          {"label":"Guard","value":"Does not stop it","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"13","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 0.90 m","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":""}
         ],
         "notes":[]},
        {"slug":"clinch","name":"Clinch","image":"moves/1-clinch.webp","clip":"moves/1-clinch.mp4","context":"","input":[["Forward","Throw"]],
         "timings":[
          {"label":"Startup","value":"10","tone":"startup","sub":""},
          {"label":"Active","value":"11-14","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"19","tone":"recovery","sub":"on a miss"},
          {"label":"Total","value":"33","tone":"","sub":"on a miss"},
          {"label":"Grip","value":"F11","tone":"grab","sub":""},
          {"label":"Break","value":"8 F","tone":"grab","sub":"Tap Throw after grip or up to 5 F early"},
          {"label":"Finish","value":"9 F","tone":"grab","sub":"Earliest choice after grip"},
          {"label":"Timeout","value":"47 F","tone":"grab","sub":"Even after automatic release"}
         ],
         "details":[
          {"label":"Level","value":"Grab","tone":"","sub":""},
          {"label":"Guard","value":"Does not stop it","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"7","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 0.97 m","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":""}
         ],
         "notes":[]}
    ]},
    {"id":"clinch","title":"Clinch finishes","moves":[
        {"slug":"clinch-short-knee","name":"Clinch short knee","image":"moves/1-clinch-short-knee.webp","clip":"moves/1-clinch-short-knee.mp4","context":"In the clinch","input":[["Low"]],
         "timings":[
          {"label":"Startup","value":"11","tone":"startup","sub":""},
          {"label":"Active","value":"12-15","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"17","tone":"recovery","sub":""},
          {"label":"Total","value":"32","tone":"","sub":""},
          {"label":"On hit","value":"+5","tone":"plus","sub":""},
          {"label":"On block","value":"-7","tone":"minus","sub":""}
         ],
         "details":[
          {"label":"Damage","value":"33.3","tone":"","sub":""},
          {"label":"Stun hit / block","value":"24 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"Mid","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Stamina","value":"9","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"contact F13"}
         ],
         "notes":["The opponent is let go as the knee starts."]},
        {"slug":"clinch-inside-trip","name":"Clinch inside trip","image":"moves/1-clinch-inside-trip.webp","clip":"moves/1-clinch-inside-trip.mp4","context":"In the clinch","input":[["Throw"]],
         "timings":[
          {"label":"Break","value":"9 F","tone":"grab","sub":"Tap Throw from F1"},
          {"label":"Release","value":"F23","tone":"grab","sub":""},
          {"label":"Landing","value":"F36","tone":"grab","sub":""},
          {"label":"Advantage","value":"+85","tone":"plus","sub":"you act F40, opponent F125"}
         ],
         "details":[
          {"label":"Damage","value":"14.1","tone":"","sub":"Landing cannot KO"},
          {"label":"Level","value":"Grab","tone":"","sub":""},
          {"label":"Stamina","value":"10","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"F1 is the frame the finish starts"}
         ],
         "notes":[]},
        {"slug":"foot-sweep","name":"Foot sweep","image":"moves/1-foot-sweep.webp","clip":"moves/1-foot-sweep.mp4","context":"In the clinch","input":[["Jab"]],
         "timings":[
          {"label":"Break","value":"9 F","tone":"grab","sub":"Tap Throw from F1"},
          {"label":"Release","value":"F20","tone":"grab","sub":""},
          {"label":"Landing","value":"F29","tone":"grab","sub":""},
          {"label":"Advantage","value":"+87","tone":"plus","sub":"you act F31, opponent F118"}
         ],
         "details":[
          {"label":"Damage","value":"14.1","tone":"","sub":"Landing cannot KO"},
          {"label":"Level","value":"Grab","tone":"","sub":""},
          {"label":"Stamina","value":"8","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"F1 is the frame the finish starts"}
         ],
         "notes":["Grappler only."]},
        {"slug":"shoulder-throw","name":"Shoulder throw","image":"moves/1-shoulder-throw.webp","clip":"moves/1-shoulder-throw.mp4","context":"In the clinch","input":[["Cross"]],
         "timings":[
          {"label":"Break","value":"9 F","tone":"grab","sub":"Tap Throw from F1"},
          {"label":"Release","value":"F53","tone":"grab","sub":""},
          {"label":"Landing","value":"F70","tone":"grab","sub":""},
          {"label":"Advantage","value":"+84","tone":"plus","sub":"you act F75, opponent F159"}
         ],
         "details":[
          {"label":"Damage","value":"33.0","tone":"","sub":"Landing cannot KO"},
          {"label":"Level","value":"Grab","tone":"","sub":""},
          {"label":"Stamina","value":"16","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"F1 is the frame the finish starts"}
         ],
         "notes":["Grappler only."]}
    ]},
    {"id":"ground","title":"Breaks and ground","moves":[
        {"slug":"grab-break","name":"Grab break","image":"moves/1-grab-break.webp","clip":"moves/1-grab-break.mp4","context":"Opponent grabs you","input":[["Throw"]],
         "timings":[
          {"label":"Window","value":"8 F","tone":"grab","sub":"After grip or up to 5 F early"},
          {"label":"Recovery","value":"15 F","tone":"recovery","sub":"hitstop included"},
          {"label":"Advantage","value":"0","tone":"even","sub":""}
         ],
         "details":[
          {"label":"Sample","value":"0.72 m","tone":"","sub":"against the opponent's inside trip"}
         ],
         "notes":[]},
        {"slug":"breakfall","name":"Breakfall","image":"moves/1-breakfall.webp","clip":"moves/1-breakfall.mp4","context":"Hold in the air","input":[["Guard"]],
         "timings":[
          {"label":"Full brace","value":"6 F","tone":"grab","sub":"before landing"},
          {"label":"Damage saved","value":"45%","tone":"plus","sub":""}
         ],
         "details":[
          {"label":"Damage","value":"10.7","tone":"","sub":"19.5 without guard"},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"after the opponent's inside trip lands"}
         ],
         "notes":[]},
        {"slug":"ground-roll","name":"Roll","image":"moves/1-ground-roll.webp","clip":"moves/1-ground-roll.mp4","context":"You are on the ground","input":[["Sidestep"]],
         "timings":[
          {"label":"Window","value":"29 F","tone":"grab","sub":"from landing, 0.48 s"},
          {"label":"Stand up","value":"118 F","tone":"recovery","sub":"after landing, rolling at once"}
         ],
         "details":[
          {"label":"Stamina","value":"12","tone":"","sub":""},
          {"label":"Travel","value":"0.87 m","tone":"","sub":"sideways"},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"after the opponent's inside trip lands"}
         ],
         "notes":[]},
        {"slug":"stand-up","name":"Stand up","image":"moves/1-stand-up.webp","clip":"moves/1-stand-up.mp4","context":"You are on the ground","input":[],
         "timings":[
          {"label":"Stand up","value":"88 F","tone":"recovery","sub":"after landing, no roll"},
          {"label":"Guard","value":"82 F","tone":"active","sub":"after landing, holding Guard"}
         ],
         "details":[
          {"label":"Sample","value":"0.72 m","tone":"","sub":"after the opponent's inside trip lands"}
         ],
         "notes":[]},
        {"slug":"pin","name":"Pin","image":"moves/1-pin.webp","clip":"moves/1-pin.mp4","context":"Opponent is on the ground","input":[["Throw"]],
         "timings":[
          {"label":"Opens","value":"6 F","tone":"grab","sub":"after your inside trip lands"},
          {"label":"Window","value":"24 F","tone":"grab","sub":""},
          {"label":"Entry","value":"22 F","tone":"startup","sub":""},
          {"label":"Release","value":"+54 / +114 F","tone":"recovery","sub":"loose / holding Guard"}
         ],
         "details":[
          {"label":"Stamina","value":"13","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"after your inside trip lands"},
          {"label":"Stop a bridge","value":"10","tone":"","sub":"stamina"}
         ],
         "notes":["Face them up close. One pin per fall. A roll beats a pin. Pins cannot win.","Hold Guard to apply pressure. Match the bridge direction once or tap Throw to release."]},
        {"slug":"pin-escape","name":"Pin escape","image":"moves/1-pin-escape.webp","clip":"moves/1-pin-escape.mp4","context":"You are pinned","input":[["Throw"]],
         "timings":[
          {"label":"Quick escape","value":"+1 to +21 F","tone":"grab","sub":"after pin starts"},
          {"label":"Bridge","value":"18 F","tone":"active","sub":"from +22 F"}
         ],
         "details":[
          {"label":"Stamina","value":"12","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"after the opponent's inside trip lands"}
         ],
         "notes":["Tap Throw early. Once pinned, add a sidestep to choose a side. If blocked, tap again."]}
    ]}
   ]},
  {"id":2,"slug":"striker","name":"Striker","kg":92,"height":1.89,"lead":"right","delay":2,
   "groups":[
    {"id":"strikes","title":"Strikes","moves":[
        {"slug":"jab","name":"Jab","image":"moves/2-jab.webp","clip":"moves/2-jab.mp4","context":"","input":[["Jab"]],
         "timings":[
          {"label":"Startup","value":"11","tone":"startup","sub":""},
          {"label":"Active","value":"12-14","tone":"active","sub":"3 F"},
          {"label":"Recovery","value":"12","tone":"recovery","sub":""},
          {"label":"Total","value":"26","tone":"","sub":""},
          {"label":"On hit","value":"+1","tone":"plus","sub":"+1 to +2"},
          {"label":"On block","value":"-4","tone":"minus","sub":"-4 to -2"}
         ],
         "details":[
          {"label":"Damage","value":"32.6","tone":"","sub":"18.2 to 38.4"},
          {"label":"Stun hit / block","value":"15 / 10","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"4 / 3","tone":"","sub":""},
          {"label":"Level","value":"High","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"4","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.33 m","tone":"","sub":""},
          {"label":"Sample","value":"1.12 m","tone":"","sub":"contact F12"}
         ],
         "notes":[]},
        {"slug":"cross","name":"Cross","image":"moves/2-cross.webp","clip":"moves/2-cross.mp4","context":"","input":[["Cross"]],
         "timings":[
          {"label":"Startup","value":"18","tone":"startup","sub":""},
          {"label":"Active","value":"19-22","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"21","tone":"recovery","sub":""},
          {"label":"Total","value":"43","tone":"","sub":""},
          {"label":"On hit","value":"+1","tone":"plus","sub":"+1 to +2"},
          {"label":"On block","value":"-11","tone":"minus","sub":"-11 to -9"}
         ],
         "details":[
          {"label":"Damage","value":"109.7","tone":"","sub":"35.9 to 122.7"},
          {"label":"Stun hit / block","value":"24 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"High","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"12","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.38 m","tone":"","sub":""},
          {"label":"Sample","value":"1.22 m","tone":"","sub":"contact F20"}
         ],
         "notes":[]},
        {"slug":"body-cross","name":"Body cross","image":"moves/2-body-cross.webp","clip":"moves/2-body-cross.mp4","context":"","input":[["Crouch","Cross"]],
         "timings":[
          {"label":"Startup","value":"18","tone":"startup","sub":""},
          {"label":"Active","value":"19-22","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"21","tone":"recovery","sub":""},
          {"label":"Total","value":"43","tone":"","sub":""},
          {"label":"On hit","value":"+1","tone":"plus","sub":"0 to +2"},
          {"label":"On block","value":"-11","tone":"minus","sub":"-11 to -10"}
         ],
         "details":[
          {"label":"Damage","value":"57.3","tone":"","sub":"17.4 to 63.6"},
          {"label":"Stun hit / block","value":"24 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"Mid","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Gets hit","tone":"","sub":""},
          {"label":"Stamina","value":"11","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.38 m","tone":"","sub":""},
          {"label":"Sample","value":"1.22 m","tone":"","sub":"contact F20"}
         ],
         "notes":[]},
        {"slug":"lead-hook","name":"Lead hook","image":"moves/2-lead-hook.webp","clip":"moves/2-lead-hook.mp4","context":"","input":[["Back","Jab"]],
         "timings":[
          {"label":"Startup","value":"14","tone":"startup","sub":""},
          {"label":"Active","value":"15-18","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"16","tone":"recovery","sub":""},
          {"label":"Total","value":"34","tone":"","sub":""},
          {"label":"On hit","value":"0","tone":"even","sub":"0 to +3"},
          {"label":"On block","value":"-6","tone":"minus","sub":"-6 to -3"}
         ],
         "details":[
          {"label":"Damage","value":"40.3","tone":"","sub":"21.0 to 50.1"},
          {"label":"Stun hit / block","value":"19 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"3 / 3","tone":"","sub":""},
          {"label":"Level","value":"High","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"8","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.13 m","tone":"","sub":""},
          {"label":"Sample","value":"0.86 m","tone":"","sub":"contact F15"}
         ],
         "notes":[]},
        {"slug":"low-kick","name":"Low kick","image":"moves/2-low-kick.webp","clip":"moves/2-low-kick.mp4","context":"","input":[["Low"]],
         "timings":[
          {"label":"Startup","value":"16","tone":"startup","sub":""},
          {"label":"Active","value":"17-21","tone":"active","sub":"5 F"},
          {"label":"Recovery","value":"20","tone":"recovery","sub":""},
          {"label":"Total","value":"41","tone":"","sub":""},
          {"label":"On hit","value":"-5","tone":"minus","sub":"-5 to -3"},
          {"label":"On block","value":"-11","tone":"minus","sub":"-11 to -8"}
         ],
         "details":[
          {"label":"Leg injury","value":"23.8","tone":"","sub":"No health loss"},
          {"label":"Stun hit / block","value":"19 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"Low","tone":"","sub":""},
          {"label":"Guard","value":"Crouching","tone":"","sub":""},
          {"label":"Crouch","value":"Gets hit","tone":"","sub":""},
          {"label":"Stamina","value":"10","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.78 m","tone":"","sub":""},
          {"label":"Sample","value":"1.22 m","tone":"","sub":"contact F17"}
         ],
         "notes":[]},
        {"slug":"body-kick","name":"Body kick","image":"moves/2-body-kick.webp","clip":"moves/2-body-kick.mp4","context":"","input":[["Kick"]],
         "timings":[
          {"label":"Startup","value":"23","tone":"startup","sub":""},
          {"label":"Active","value":"24-28","tone":"active","sub":"5 F"},
          {"label":"Recovery","value":"25","tone":"recovery","sub":""},
          {"label":"Total","value":"53","tone":"","sub":""},
          {"label":"On hit","value":"-4","tone":"minus","sub":"-4 to -3"},
          {"label":"On block","value":"-16","tone":"minus","sub":"-16 to -14"}
         ],
         "details":[
          {"label":"Damage","value":"76.0","tone":"","sub":"34.7 to 96.5"},
          {"label":"Stun hit / block","value":"24 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"Mid","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Gets hit","tone":"","sub":"at 87 of 105 gaps"},
          {"label":"Stamina","value":"15","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.66 m","tone":"","sub":""},
          {"label":"Sample","value":"1.22 m","tone":"","sub":"contact F25"}
         ],
         "notes":[]},
        {"slug":"push-kick","name":"Push kick","image":"moves/2-push-kick.webp","clip":"moves/2-push-kick.mp4","context":"","input":[["Forward","Kick"]],
         "timings":[
          {"label":"Startup","value":"19","tone":"startup","sub":""},
          {"label":"Active","value":"20-24","tone":"active","sub":"5 F"},
          {"label":"Recovery","value":"21","tone":"recovery","sub":""},
          {"label":"Total","value":"45","tone":"","sub":""},
          {"label":"On hit","value":"-1","tone":"minus","sub":"-1 to +1"},
          {"label":"On block","value":"-12","tone":"minus","sub":"-12 to -10"}
         ],
         "details":[
          {"label":"Damage","value":"31.1","tone":"","sub":"11.7 to 43.3"},
          {"label":"Stun hit / block","value":"24 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"Mid","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Gets hit","tone":"","sub":""},
          {"label":"Stamina","value":"11","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.60 m","tone":"","sub":""},
          {"label":"Sample","value":"1.32 m","tone":"","sub":"contact F20"}
         ],
         "notes":[]},
        {"slug":"short-knee","name":"Short knee","image":"moves/2-short-knee.webp","clip":"moves/2-short-knee.mp4","context":"","input":[["Back","Low"]],
         "timings":[
          {"label":"Startup","value":"13","tone":"startup","sub":""},
          {"label":"Active","value":"14-17","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"17","tone":"recovery","sub":""},
          {"label":"Total","value":"34","tone":"","sub":""},
          {"label":"On hit","value":"+4","tone":"plus","sub":""},
          {"label":"On block","value":"-7","tone":"minus","sub":""}
         ],
         "details":[
          {"label":"Damage","value":"52.1","tone":"","sub":"37.6 to 70.0"},
          {"label":"Stun hit / block","value":"24 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"Mid","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Gets hit","tone":"","sub":""},
          {"label":"Stamina","value":"9","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 0.94 m","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"contact F14"}
         ],
         "notes":[]}
    ]},
    {"id":"strings","title":"Linked punches","moves":[
        {"slug":"jab-jab","name":"1-1","image":"moves/2-jab-jab.webp","clip":"moves/2-jab-jab.mp4","context":"Jab finish","input":[["Jab"],["Jab"]],
         "timings":[
          {"label":"Startup","value":"10","tone":"startup","sub":""},
          {"label":"Active","value":"11-13","tone":"active","sub":"3 F"},
          {"label":"Recovery","value":"12","tone":"recovery","sub":""},
          {"label":"Total","value":"25","tone":"","sub":""},
          {"label":"On hit","value":"-1","tone":"minus","sub":"-1 to 0"},
          {"label":"On block","value":"-4","tone":"minus","sub":""}
         ],
         "details":[
          {"label":"Damage","value":"32.1","tone":"","sub":"28.0 to 39.7"},
          {"label":"String damage","value":"64.7","tone":"","sub":"2 punches landed"},
          {"label":"Opening hit / block","value":"0 / 4 F","tone":"","sub":"2-hit combo on hit"},
          {"label":"Stun hit / block","value":"12 / 10","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"4 / 3","tone":"","sub":""},
          {"label":"Level","value":"High","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"4","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.33 m","tone":"","sub":""},
          {"label":"Link","value":"4 to 10 F","tone":"","sub":"after the previous punch connects"},
          {"label":"Sample","value":"1.12 m","tone":"","sub":"contact F12"}
         ],
         "notes":[]},
        {"slug":"jab-cross","name":"1-2","image":"moves/2-jab-cross.webp","clip":"moves/2-jab-cross.mp4","context":"Cross finish","input":[["Jab"],["Cross"]],
         "timings":[
          {"label":"Startup","value":"12","tone":"startup","sub":""},
          {"label":"Active","value":"13-16","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"21","tone":"recovery","sub":""},
          {"label":"Total","value":"37","tone":"","sub":""},
          {"label":"On hit","value":"-12","tone":"minus","sub":""},
          {"label":"On block","value":"-10","tone":"minus","sub":""}
         ],
         "details":[
          {"label":"Damage","value":"27.8","tone":"","sub":"12.6 to 36.3"},
          {"label":"String damage","value":"60.3","tone":"","sub":"2 punches landed"},
          {"label":"Opening hit / block","value":"3 / 7 F","tone":"","sub":""},
          {"label":"Stun hit / block","value":"10 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"High","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"12","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.33 m","tone":"","sub":""},
          {"label":"Link","value":"4 to 10 F","tone":"","sub":"after the previous punch connects"},
          {"label":"Sample","value":"1.12 m","tone":"","sub":"contact F15"}
         ],
         "notes":[]},
        {"slug":"jab-jab-cross","name":"1-1-2","image":"moves/2-jab-jab-cross.webp","clip":"moves/2-jab-jab-cross.mp4","context":"Cross finish","input":[["Jab"],["Jab"],["Cross"]],
         "timings":[
          {"label":"Startup","value":"13","tone":"startup","sub":""},
          {"label":"Active","value":"14-17","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"21","tone":"recovery","sub":""},
          {"label":"Total","value":"38","tone":"","sub":""},
          {"label":"On hit","value":"-1","tone":"minus","sub":""},
          {"label":"On block","value":"-10","tone":"minus","sub":""}
         ],
         "details":[
          {"label":"Damage","value":"37.3","tone":"","sub":"21.6 to 38.2"},
          {"label":"String damage","value":"102.0","tone":"","sub":"3 punches landed"},
          {"label":"Opening hit / block","value":"7 / 8 F","tone":"","sub":""},
          {"label":"Stun hit / block","value":"21 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"High","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"12","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.33 m","tone":"","sub":""},
          {"label":"Link","value":"4 to 10 F","tone":"","sub":"after the previous punch connects"},
          {"label":"Sample","value":"1.12 m","tone":"","sub":"contact F16"}
         ],
         "notes":[]},
        {"slug":"jab-cross-jab","name":"1-2-1","image":"moves/2-jab-cross-jab.webp","clip":"moves/2-jab-cross-jab.mp4","context":"Jab finish","input":[["Jab"],["Cross"],["Jab"]],
         "timings":[
          {"label":"Startup","value":"10","tone":"startup","sub":""},
          {"label":"Active","value":"11-13","tone":"active","sub":"3 F"},
          {"label":"Recovery","value":"12","tone":"recovery","sub":""},
          {"label":"Total","value":"25","tone":"","sub":""},
          {"label":"On hit","value":"+1","tone":"plus","sub":"+1 to +2"},
          {"label":"On block","value":"-4","tone":"minus","sub":""}
         ],
         "details":[
          {"label":"Damage","value":"25.0","tone":"","sub":"16.3 to 27.8"},
          {"label":"String damage","value":"85.3","tone":"","sub":"3 punches landed"},
          {"label":"Opening hit / block","value":"5 / 1 F","tone":"","sub":""},
          {"label":"Stun hit / block","value":"14 / 10","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"4 / 3","tone":"","sub":""},
          {"label":"Level","value":"High","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"4","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 1.33 m","tone":"","sub":""},
          {"label":"Link","value":"4 to 10 F","tone":"","sub":"after the previous punch connects"},
          {"label":"Sample","value":"1.12 m","tone":"","sub":"contact F12"}
         ],
         "notes":[]}
    ]},
    {"id":"grabs","title":"Grabs","moves":[
        {"slug":"inside-trip","name":"Inside trip","image":"moves/2-inside-trip.webp","clip":"moves/2-inside-trip.mp4","context":"","input":[["Throw"]],
         "timings":[
          {"label":"Startup","value":"13","tone":"startup","sub":""},
          {"label":"Active","value":"14-16","tone":"active","sub":"3 F"},
          {"label":"Recovery","value":"23","tone":"recovery","sub":"on a miss"},
          {"label":"Total","value":"39","tone":"","sub":"on a miss"},
          {"label":"Grip","value":"F14","tone":"grab","sub":""},
          {"label":"Break","value":"8 F","tone":"grab","sub":"Tap Throw after grip or up to 5 F early"},
          {"label":"Release","value":"F36","tone":"grab","sub":""},
          {"label":"Landing","value":"F48","tone":"grab","sub":""},
          {"label":"Advantage","value":"+83","tone":"plus","sub":"you act F53, opponent F136"}
         ],
         "details":[
          {"label":"Damage","value":"19.5","tone":"","sub":"Landing cannot KO"},
          {"label":"Level","value":"Grab","tone":"","sub":""},
          {"label":"Guard","value":"Does not stop it","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"10","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 0.97 m","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":""}
         ],
         "notes":[]},
        {"slug":"turn-throw","name":"Turn throw","image":"moves/2-turn-throw.webp","clip":"moves/2-turn-throw.mp4","context":"","input":[["Back","Throw"]],
         "timings":[
          {"label":"Startup","value":"16","tone":"startup","sub":""},
          {"label":"Active","value":"17-19","tone":"active","sub":"3 F"},
          {"label":"Recovery","value":"26","tone":"recovery","sub":"on a miss"},
          {"label":"Total","value":"45","tone":"","sub":"on a miss"},
          {"label":"Grip","value":"F17","tone":"grab","sub":""},
          {"label":"Break","value":"8 F","tone":"grab","sub":"Tap Throw after grip or up to 5 F early"},
          {"label":"Release","value":"F39","tone":"grab","sub":""},
          {"label":"Landing","value":"F53","tone":"grab","sub":""},
          {"label":"Advantage","value":"+86","tone":"plus","sub":"you act F56, opponent F142"}
         ],
         "details":[
          {"label":"Damage","value":"41.3","tone":"","sub":"Landing cannot KO"},
          {"label":"Level","value":"Grab","tone":"","sub":""},
          {"label":"Guard","value":"Does not stop it","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"13","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 0.92 m","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":""}
         ],
         "notes":[]},
        {"slug":"clinch","name":"Clinch","image":"moves/2-clinch.webp","clip":"moves/2-clinch.mp4","context":"","input":[["Forward","Throw"]],
         "timings":[
          {"label":"Startup","value":"12","tone":"startup","sub":""},
          {"label":"Active","value":"13-16","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"19","tone":"recovery","sub":"on a miss"},
          {"label":"Total","value":"35","tone":"","sub":"on a miss"},
          {"label":"Grip","value":"F13","tone":"grab","sub":""},
          {"label":"Break","value":"8 F","tone":"grab","sub":"Tap Throw after grip or up to 5 F early"},
          {"label":"Finish","value":"9 F","tone":"grab","sub":"Earliest choice after grip"},
          {"label":"Timeout","value":"47 F","tone":"grab","sub":"Even after automatic release"}
         ],
         "details":[
          {"label":"Level","value":"Grab","tone":"","sub":""},
          {"label":"Guard","value":"Does not stop it","tone":"","sub":""},
          {"label":"Crouch","value":"Avoids","tone":"","sub":""},
          {"label":"Stamina","value":"7","tone":"","sub":""},
          {"label":"Reach","value":"0.62 to 0.99 m","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":""}
         ],
         "notes":[]}
    ]},
    {"id":"clinch","title":"Clinch finishes","moves":[
        {"slug":"clinch-short-knee","name":"Clinch short knee","image":"moves/2-clinch-short-knee.webp","clip":"moves/2-clinch-short-knee.mp4","context":"In the clinch","input":[["Low"]],
         "timings":[
          {"label":"Startup","value":"13","tone":"startup","sub":""},
          {"label":"Active","value":"14-17","tone":"active","sub":"4 F"},
          {"label":"Recovery","value":"17","tone":"recovery","sub":""},
          {"label":"Total","value":"34","tone":"","sub":""},
          {"label":"On hit","value":"+4","tone":"plus","sub":""},
          {"label":"On block","value":"-7","tone":"minus","sub":""}
         ],
         "details":[
          {"label":"Damage","value":"52.1","tone":"","sub":""},
          {"label":"Stun hit / block","value":"24 / 13","tone":"","sub":""},
          {"label":"Hitstop hit / block","value":"7 / 3","tone":"","sub":""},
          {"label":"Level","value":"Mid","tone":"","sub":""},
          {"label":"Guard","value":"Standing","tone":"","sub":""},
          {"label":"Stamina","value":"9","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"contact F14"}
         ],
         "notes":["The opponent is let go as the knee starts."]},
        {"slug":"clinch-inside-trip","name":"Clinch inside trip","image":"moves/2-clinch-inside-trip.webp","clip":"moves/2-clinch-inside-trip.mp4","context":"In the clinch","input":[["Throw"]],
         "timings":[
          {"label":"Break","value":"9 F","tone":"grab","sub":"Tap Throw from F1"},
          {"label":"Release","value":"F23","tone":"grab","sub":""},
          {"label":"Landing","value":"F35","tone":"grab","sub":""},
          {"label":"Advantage","value":"+83","tone":"plus","sub":"you act F40, opponent F123"}
         ],
         "details":[
          {"label":"Damage","value":"19.5","tone":"","sub":"Landing cannot KO"},
          {"label":"Level","value":"Grab","tone":"","sub":""},
          {"label":"Stamina","value":"10","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"F1 is the frame the finish starts"}
         ],
         "notes":[]}
    ]},
    {"id":"ground","title":"Breaks and ground","moves":[
        {"slug":"grab-break","name":"Grab break","image":"moves/2-grab-break.webp","clip":"moves/2-grab-break.mp4","context":"Opponent grabs you","input":[["Throw"]],
         "timings":[
          {"label":"Window","value":"8 F","tone":"grab","sub":"After grip or up to 5 F early"},
          {"label":"Recovery","value":"15 F","tone":"recovery","sub":"hitstop included"},
          {"label":"Advantage","value":"0","tone":"even","sub":""}
         ],
         "details":[
          {"label":"Sample","value":"0.72 m","tone":"","sub":"against the opponent's inside trip"}
         ],
         "notes":[]},
        {"slug":"breakfall","name":"Breakfall","image":"moves/2-breakfall.webp","clip":"moves/2-breakfall.mp4","context":"Hold in the air","input":[["Guard"]],
         "timings":[
          {"label":"Full brace","value":"6 F","tone":"grab","sub":"before landing"},
          {"label":"Damage saved","value":"45%","tone":"plus","sub":""}
         ],
         "details":[
          {"label":"Damage","value":"7.8","tone":"","sub":"14.1 without guard"},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"after the opponent's inside trip lands"}
         ],
         "notes":[]},
        {"slug":"ground-roll","name":"Roll","image":"moves/2-ground-roll.webp","clip":"moves/2-ground-roll.mp4","context":"You are on the ground","input":[["Sidestep"]],
         "timings":[
          {"label":"Window","value":"29 F","tone":"grab","sub":"from landing, 0.48 s"},
          {"label":"Stand up","value":"118 F","tone":"recovery","sub":"after landing, rolling at once"}
         ],
         "details":[
          {"label":"Stamina","value":"12","tone":"","sub":""},
          {"label":"Travel","value":"0.76 m","tone":"","sub":"sideways"},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"after the opponent's inside trip lands"}
         ],
         "notes":[]},
        {"slug":"stand-up","name":"Stand up","image":"moves/2-stand-up.webp","clip":"moves/2-stand-up.mp4","context":"You are on the ground","input":[],
         "timings":[
          {"label":"Stand up","value":"89 F","tone":"recovery","sub":"after landing, no roll"},
          {"label":"Guard","value":"82 F","tone":"active","sub":"after landing, holding Guard"}
         ],
         "details":[
          {"label":"Sample","value":"0.72 m","tone":"","sub":"after the opponent's inside trip lands"}
         ],
         "notes":[]},
        {"slug":"pin","name":"Pin","image":"moves/2-pin.webp","clip":"moves/2-pin.mp4","context":"Opponent is on the ground","input":[["Throw"]],
         "timings":[
          {"label":"Opens","value":"6 F","tone":"grab","sub":"after your inside trip lands"},
          {"label":"Window","value":"24 F","tone":"grab","sub":""},
          {"label":"Entry","value":"22 F","tone":"startup","sub":""},
          {"label":"Release","value":"+54 / +114 F","tone":"recovery","sub":"loose / holding Guard"}
         ],
         "details":[
          {"label":"Stamina","value":"13","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"after your inside trip lands"},
          {"label":"Stop a bridge","value":"10","tone":"","sub":"stamina"}
         ],
         "notes":["Face them up close. One pin per fall. A roll beats a pin. Pins cannot win.","Hold Guard to apply pressure. Match the bridge direction once or tap Throw to release."]},
        {"slug":"pin-escape","name":"Pin escape","image":"moves/2-pin-escape.webp","clip":"moves/2-pin-escape.mp4","context":"You are pinned","input":[["Throw"]],
         "timings":[
          {"label":"Quick escape","value":"+1 to +21 F","tone":"grab","sub":"after pin starts"},
          {"label":"Bridge","value":"18 F","tone":"active","sub":"from +22 F"}
         ],
         "details":[
          {"label":"Stamina","value":"12","tone":"","sub":""},
          {"label":"Sample","value":"0.72 m","tone":"","sub":"after the opponent's inside trip lands"}
         ],
         "notes":["Tap Throw early. Once pinned, add a sidestep to choose a side. If blocked, tap again."]}
    ]}
   ]}
 ]
};
